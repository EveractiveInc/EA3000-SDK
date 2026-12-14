# Devcontainer

The SDK ships a slim devcontainer with:

- ARM GCC **10-2020-q4**
- CMake and Ninja
- Python 3
- SEGGER J-Link command-line tools (`JLinkExe`)
- `ea3000-flash` (signing and Serial Wire Debug (SWD) programming through pyOCD)

`.devcontainer/devcontainer.json` already runs the container `--privileged` with `/dev/bus/usb` mounted, which USB debug probes need.

## Quick start

1. Install Docker: [Docker Desktop](https://www.docker.com/products/docker-desktop/) on Windows and macOS, Docker Engine on Linux. Then install the **Dev Containers** extension.
2. Clone this repository.
3. Run **Dev Containers: Reopen in Container**.
4. Build and flash as in Section 4, [Programming firmware (SWD)](programming.md).

On Windows, attach the probe to WSL 2 with `usbipd` before flashing. On macOS, USB does not reach the container; run `ea3000-flash` on the Mac host.

## Rebuild container image

Command Palette → **Dev Containers: Rebuild Container**
