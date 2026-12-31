# MotoGP 13 Android

An experimental Android port of MotoGP 13, created through static
recompilation of the Xbox 360 version, with a native Android launcher.
This project is under active development.

## Status

- Gameplay and races are playable.
- The Qatar night race renders in full: track, buildings, banners,
  riders, HUD, split times, and speed indicator.
- Menus run at approximately 29 FPS on the test device.
- Race performance is currently around 10-12 FPS on the test device.
- Known visual issues include a horizontal dark band on the daytime
  grid, bright boxes left by night-race bloom, and some riders and
  bikes appearing too white.

## Launcher

The launcher source is in the `android/` directory. Prebuilt launcher
APKs will be published through the Releases page. The launcher contains
only the interface and runtime; game files must be provided by the user.

## Game files

This repository and its release packages contain only recompilation and
runtime code. No game files are included. Users must provide their own
legally obtained copy of the game. This project does not provide,
distribute, or link to downloads of game files.

## Disclaimer

This is an unofficial fan-made project. It is not affiliated with,
endorsed by, or sponsored by the MotoGP rights holders or the original
game's developers and publishers. All trademarks belong to their
respective owners.

## License

This project's code is licensed under the GNU GPL v3.0; see `LICENSE`.
Third-party components remain under their respective licenses; see
`THIRD_PARTY_NOTICES.md`.
