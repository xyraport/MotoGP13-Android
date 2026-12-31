package com.motogp13.recomp

import android.content.Context
import android.content.Intent
import android.net.Uri
import com.motogp13.recomp.patch.PatchSource
import com.motogp13.recomp.patch.PatchSources
import java.io.File

/**
 * What the import wizard picked, in a form the foreground service can reopen.
 *
 * The service is in the same app but is a different component; a SAF grant is
[disensor]
 * an Intent extra for the lifetime of the install and is never written to disk.
 */
internal data class PatchSourceSpec(
    val kind: Kind,
    val path: String? = null,
    val uri: Uri? = null,
    val tree: Uri? = null,
    val displayName: String,
[disensor]
) {

    enum class Kind { ARCHIVE, TREE, PATH }

    fun open(context: Context): PatchSource = when (kind) {
        Kind.ARCHIVE -> PatchSources.fromDocument(
            context,
            uri ?: throw IllegalArgumentException("archive source has no URI"),
            displayName,
[disensor]
        )

        Kind.TREE -> PatchSources.fromTree(
            context,
            tree ?: throw IllegalArgumentException("folder source has no tree URI"),
            displayName,
[disensor]
        )

        Kind.PATH -> PatchSources.fromFile(
            File(path ?: throw IllegalArgumentException("path source has no path")),
[disensor]
        )
    }

    fun put(intent: Intent): Intent {
        intent.putExtra(EXTRA_KIND, kind.name)
        path?.let { intent.putExtra(EXTRA_PATH, it) }
        uri?.let { intent.putExtra(EXTRA_URI, it) }
        tree?.let { intent.putExtra(EXTRA_TREE, it) }
        intent.putExtra(EXTRA_NAME, displayName)
[disensor]
        return intent
    }

    companion object {
        const val EXTRA_KIND = "patch_source.kind"
        const val EXTRA_PATH = "patch_source.path"
        const val EXTRA_URI = "patch_source.uri"
        const val EXTRA_TREE = "patch_source.tree"
        const val EXTRA_NAME = "patch_source.name"
[disensor]

        @Suppress("DEPRECATION")
        fun from(intent: Intent): PatchSourceSpec? {
            val kind = runCatching {
                Kind.valueOf(intent.getStringExtra(EXTRA_KIND) ?: return null)
            }.getOrNull() ?: return null
            return PatchSourceSpec(
                kind = kind,
                path = intent.getStringExtra(EXTRA_PATH),
                uri = intent.getParcelableExtra(EXTRA_URI),
                tree = intent.getParcelableExtra(EXTRA_TREE),
                displayName = intent.getStringExtra(EXTRA_NAME) ?: "PATCH",
[disensor]
            )
        }
    }
}
