plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.android")
}

// The native build is the repository's own CMakeLists.txt, two folders up.
// Nothing about the runtime is duplicated here: the same project that makes
// the desktop executable makes libmotogp13.so, with ANDROID set (cmake/android.cmake).
val repositoryRoot = file("../..")

// What a build machine may set, so that a CI job does not need a patched copy
// of this file (.github/workflows/android.yml):
//
//   MGP13_NDK_VERSION        which NDK to use, when the runner has another one
//   MGP13_VERSION_NAME       the release this apk is, without the leading "v"
//                          ("0.0.1"); the workflow takes it from the tag
//   MGP13_VERSION_CODE       the number Android compares to decide whether an apk
//                          is an update; the workflow sets it when it must
//   MGP13_NATIVE_OPTIMISATION  -O2 compiles the recompiled tree a good deal
//                          quicker than -O3 and runs within a few percent of
//                          it; a runner with six hours cares about that
//   MGP13_COMPILER_LAUNCHER  ccache, usually
//   MGP13_XEX_SHA256_SP/MP   the hashes the installer checks a player's own
//                          copy against, for a build that has the recompiled
//                          sources but not the disc they came from
//   MGP13_KEYSTORE and friends  a signing key, so the apk is installable
fun setting(name: String): String? = System.getenv(name)?.trim()?.ifEmpty { null }

// The retail default.xex the app installs: the Kotlin folder import checks it before copying 6 GB.
val gameXexSha256 = setting("MGP13_XEX_SHA256_SP") ?: "18d1e93ee219bd590b2558b6004b05785a36e3bcb01219ef0bccb4bab3552c5d"

// The app's own sources have to be here. They went missing once -- written,
// built against, and never committed -- and the result was an apk that
// installed, launched, and died on a manifest pointing at classes that did
// not exist. An empty source tree is not a warning, it is a broken build.
val kotlinSources = fileTree("src/main/java") { include("**/*.kt") }.files
if (kotlinSources.size < 10) {
    throw GradleException(
        "Only ${kotlinSources.size} Kotlin sources under android/app/src/main/java. " +
            "The app cannot be built from this tree -- check that they are committed " +
            "(git ls-files '*.kt')."
    )
}

android {
    namespace = "com.motogp13.recomp"
    compileSdk = 35
    // r27+ aligns a library for 16 KB pages by default and clang is new enough.
    ndkVersion = setting("MGP13_NDK_VERSION") ?: "28.2.13676358"

    defaultConfig {
        applicationId = "com.motogp13.recomp"
        // A build with its own package (MGP13_APP_ID_SUFFIX=diag gives
        // com.motogp13.recomp.diag) installs beside the release instead of over
        // it, which is what a diagnostic build next to a working one wants.
        setting("MGP13_APP_ID_SUFFIX")?.let { applicationIdSuffix = ".$it" }
        // Android 8.0. AAudio, ASurfaceControl-free presenting, and the
        // Vulkan 1.1 drivers this renderer needs all predate it; below that
        // there is no device with the memory to run this anyway.
        minSdk = 26
        targetSdk = 35
        // Bump EVERY published release: Android refuses to install an update
        // whose versionCode is at or below the installed one. CI may set
        // MGP13_VERSION_CODE instead of editing this file.
        // 16: v0.0.2-alpha, over 15 (v0.0.2), and v0.0.1, where the names started
        // again: the code never goes back, or an installed copy would refuse it.
        // 17: v0.1.0. 18: v0.1.1. 23: 0.3.2-rc2.
        versionCode = setting("MGP13_VERSION_CODE")?.toIntOrNull() ?: 23
        // Which build this is, carried inside the apk. "The wrong apk" has
        // cost more than one evening, and every time the only way to settle
        // it was to guess. The launcher shows this and Android's app info
        // shows it, so the file on the phone can be matched against the run
        // that made it without downloading anything twice.
        // The release the build is from, which is what a report has to say to
        // be acted on. It was "1.0" -- a number no release ever had.
        versionName = "${setting("MGP13_VERSION_NAME") ?: "0.3.2-rc2"} " +
            "(${setting("MGP13_BUILD_SHA") ?: "local"})"
        buildConfigField("String", "MGP_XEX_SHA256", "\"$gameXexSha256\"")
        buildConfigField("String", "BUILD_SHA", "\"${setting("MGP13_BUILD_SHA") ?: "local"}\"")
        buildConfigField("String", "BUILD_STAMP", "\"${setting("MGP13_BUILD_STAMP") ?: "unstamped"}\"")

        ndk {
            // The guest's address space is 4 GiB reserved in one mapping, so
            // a 32-bit process cannot host it at all.
            abiFilters += "arm64-v8a"
        }

        externalNativeBuild {
            cmake {
                arguments += listOf(
                    "-DANDROID_STL=c++_shared",
                    // The runtime's optional parts, all off: they cost frames
                    // and the phone has none to spare.
                    "-DMGP13_DIAGNOSTICS=OFF",
                    "-DMGP13_USE_SDL=OFF",
                    "-DMGP13_LOGGING=ON",
                    "-DCMAKE_BUILD_TYPE=Release",
                )
                setting("MGP13_COMPILER_LAUNCHER")?.let {
                    arguments += listOf(
                        "-DCMAKE_C_COMPILER_LAUNCHER=$it",
                        "-DCMAKE_CXX_COMPILER_LAUNCHER=$it",
                    )
                }
                val sp = setting("MGP13_XEX_SHA256_SP") ?: "18d1e93ee219bd590b2558b6004b05785a36e3bcb01219ef0bccb4bab3552c5d"
                val mp = setting("MGP13_XEX_SHA256_MP") ?: "18d1e93ee219bd590b2558b6004b05785a36e3bcb01219ef0bccb4bab3552c5d"
                arguments += listOf("-DMGP13_XEX_SHA256_SP=$sp", "-DMGP13_XEX_SHA256_MP=$mp")
                cppFlags += (setting("MGP13_NATIVE_OPTIMISATION") ?: "-O3")
            }
        }
    }

    // One executable, one app: MotoGP 13 is installed from the disc as it is.
    defaultConfig {
        resValue("string", "app_name", "MotoGP 13")
    }

    // -PprebuiltNative=<dir with arm64-v8a/*.so> packages libraries built by
    // ./build.sh instead of compiling the 1,600 generated units a second time here.
    val prebuiltNative = providers.gradleProperty("prebuiltNative").orNull
    if (prebuiltNative == null) {
        externalNativeBuild {
            cmake {
                path = File(repositoryRoot, "CMakeLists.txt")
                version = "3.22.1+"
            }
        }
    } else {
        sourceSets.getByName("main").jniLibs.srcDir(prebuiltNative)
    }

    // A release apk with no key is not installable, and an app nobody can
    // install is not a build. A key given in the environment is used; without
    // one the debug key signs it, which Android accepts and which makes it
    // plain that this is not a store build.
    signingConfigs {
        val keystorePath = setting("MGP13_KEYSTORE")
        if (keystorePath != null && file(keystorePath).exists()) {
            create("supplied") {
                storeFile = file(keystorePath)
[disensor]
                keyAlias = setting("MGP13_KEY_ALIAS")
[disensor]
            }
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.findByName("supplied")
                ?: signingConfigs.getByName("debug")
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            // The library is enormous and the debug info larger still; it is
            // kept beside the build for reading crash reports against.
            ndk { debugSymbolLevel = "SYMBOL_TABLE" }
        }
        debug {
            isMinifyEnabled = false
            isJniDebuggable = true
        }
    }

    packaging {
        jniLibs {
            // The apk is installed extracted: the runtime dlopens the
            // adrenotools hook libraries by path, and a driver loaded from a
            // zip needs real files on disk beside them.
            useLegacyPackaging = true
        }
    }

    buildFeatures {
        buildConfig = true
        viewBinding = false
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
    kotlinOptions {
        jvmTarget = "17"
    }
}

dependencies {
    implementation("androidx.core:core-ktx:1.15.0")
    implementation("androidx.appcompat:appcompat:1.7.0")
    implementation("androidx.activity:activity-ktx:1.9.3")
    implementation("androidx.documentfile:documentfile:1.0.1")

    // libarchive 3.8.1. 1.1.6 is the last release whose arm64 .so is built
    // for 16 KB pages; 1.1.7 needs compileSdk 37.
    implementation("me.zhanghai.android.libarchive:library:1.1.6")

    testImplementation("junit:junit:4.13.2")
}
