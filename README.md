# LCE Infinite Worlds (Legacy Console Edition)
An unofficial Legacy Console Edition fork that adds **infinite worlds** on Windows.

> This is an independent fork. It is not affiliated with or endorsed by its upstream project.
> Upstream: [neoStudiosLCE](https://git.neolegacy.dev/neoStudiosLCE) (the upstream name is not used here, as its README asks).

# What it adds
- Two new world sizes in *Create World > More Options*:
  - **Large XXL**: 1024 x 1024 chunks (16,384 x 16,384 blocks).
  - **Infinite**: up to +/-4,194,304 blocks from the origin.
- Chunk caches use a sparse grid, so memory follows the explored area, not the world size.
- Chunks far from every player are unloaded and freed, on both the server and the client.
- The renderer keeps a window of chunks around each player instead of one slot per world position.
- Network: chunk "sent" flags are per chunk, and the packets that carried coordinates as `short` now support large coordinates. Normal-size worlds keep the old wire format.

Known limits:
- Rendering and movement start to jitter past roughly 100,000 blocks (float precision, as in Java Edition).
- The save container is capped at 2 GB.
- Only Windows64 gets the new sizes; consoles keep their original limits.

# Acknowledgments
This fork builds on the work of:
- neoStudiosLCE and its contributors (upstream).
- [itsRevela/LCE-Revelations](https://git.revela.dev/itsRevela/LCE-Revelations)
- [Patoke/LCERenewed](https://github.com/Patoke/LCERenewed)
- [GabsPuNs/Project-Zenith](https://github.com/GabsPuNs/Project-Zenith-Main)

# Build & Run

## Windows
1. Install [Visual Studio 2022](https://aka.ms/vs/17/release/vs_community.exe) or [newer](https://visualstudio.microsoft.com/downloads/).
2. Clone the repository with its submodules (`git clone --recursive`).
3. Open the project folder from Visual Studio.
4. Set the build configuration to **Windows64 - Debug** (Release is also ok but missing some debug features), then build and run.

## GNU/Linux
- Nix: `nix run .#client` (not recommended)
- Generic: `./build-linux.sh`
