# PlaylistManager (Beat Saber 1.45.3 Port)

Manage all your songs and playlists in-game on Meta Quest!

Updated for **Beat Saber `1.45.3_30054`** (Scotland2 / ModsBeforeFriday), ported from [Metalit/PlaylistManager](https://github.com/Metalit/PlaylistManager).

## Installation

1. Mod Beat Saber `1.45.3_30054` with [ModsBeforeFriday](https://mbf.bsquest.xyz/).
2. Download `PlaylistManager.qmod` from [Releases](https://github.com/EuanHoll/PlaylistManager/releases) and upload it in ModsBeforeFriday.

## Building

Requires [QPM](https://github.com/QuestPackageManager/QPM.CLI), CMake, Ninja, Python 3, and Android NDK r29 (`29.0.14206865`):

```bash
qpm restore
qpm ndk resolve
qpm qmod zip
```

## Credits

* [Metalit](https://github.com/Metalit) — original author of [PlaylistManager](https://github.com/Metalit/PlaylistManager) and [PlaylistCore](https://github.com/Metalit/PlaylistCore)
