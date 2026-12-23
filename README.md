
# Linux Wi-Fi Camera – Docker-based Build System

A Docker-based build environment for Raspberry Pi 4 Linux applications, the Si917 Wi-Fi driver, and Si917 firmware.

The project uses Docker to provide reproducible build environments and GitHub Actions to automate the build and verification processes.

**Repository:** https://github.com/truong5/Linux_Wi-Fi_Camera

## 1. Project Overview

This project provides two independent build environments:

| Build Environment | Target | Architecture |
|---|---|---|
| Linux Build | Raspberry Pi 4 applications and Si917 kernel driver | ARM64 |
| Firmware Build | Si917 NCP firmware | AMD64 build environment |

### Main Features

- Dockerized build environments.
- Pinned Silicon Labs SDK and toolchain dependencies.
- Automated Linux application and kernel module builds.
- Automated Si917 firmware generation.
- GitHub Actions CI workflows.
- Docker image publishing to GitHub Container Registry (GHCR).
- Build artifact verification and upload.

## 2. Repository Structure

```text
Linux_Wi-Fi_Camera/
│
├── .github/
│   └── workflows/
│       ├── ci.yml
│       └── docker-images.yml
│
├── ci/
│   ├── docker/
│   │   ├── linux/
│   │   │   └── Dockerfile
│   │   └── firmware/
│   │       └── Dockerfile
│   │
│   └── scripts/
│       ├── linux/
│       │   └── build_linux.sh
│       └── firmware/
│           ├── apply_code_overrides.sh
│           ├── apply_linker_overrides.sh
│           ├── build_firmware.sh
│           └── copy_custom_sources.sh
│
├── kernel/
│
├── app/
│   ├── generic_command/
│   ├── streaming/
│   ├── dhcp/
│   └── wifi_app/
│
├── driver/
│   └── si917/
│
├── si917_firmware/
│   ├── code_override/
│   ├── cmake_gcc/
│   ├── serial_api/
│   ├── sl_si91x_ncp.slcp
│   └── sl_si91x_ncp.slpb
│
├── pkg.slt
├── pkg.lock
└── .gitignore
```

## 3. Prerequisites

Install the following tools:

- Git
- Docker Desktop or Docker Engine
- GitHub CLI (`gh`) for downloading the kernel build archive from GitHub Releases

Verify the installations:

```bash
git --version
docker --version
gh --version
```

For local development, clone the repository:

```bash
git clone https://github.com/truong5/Linux_Wi-Fi_Camera.git

cd Linux_Wi-Fi_Camera
```

## 4. Linux Build

The Linux Docker image contains the required compiler, build tools, libraries, and Raspberry Pi kernel headers.

### 4.1. Download the Kernel Build Archive

The Linux Dockerfile requires the Raspberry Pi kernel build archive.

Create the kernel directory:

```bash
mkdir -p kernel
```

Download the archive from GitHub Releases:

```bash
gh release download kernel-rpi-6.18.65 \
    --repo truong5/Linux_Wi-Fi_Camera \
    --pattern "rpi4-kernel-build-6.18.65.tar.gz" \
    --dir kernel
```

Verify the archive checksum:

```bash
echo "ea8f9f1feafbeb3bf5a888f7f32a3a3621aeee185e421e6e1d15016b1e768028  kernel/rpi4-kernel-build-6.18.65.tar.gz" \
    | shasum -a 256 -c -
```

### 4.2. Build the Linux Docker Image

Run from the repository root:

```bash
docker build \
    --platform linux/arm64 \
    -f ci/docker/linux/Dockerfile \
    -t si917-linux:local \
    .
```

### 4.3. Run the Linux Build

```bash
docker run --rm \
    --platform linux/arm64 \
    -v "$PWD:/workspace" \
    -w /workspace \
    si917-linux:local \
    bash ci/scripts/linux/build_linux.sh
```

The build script automatically:

1. Checks the kernel headers and kernel version.
2. Builds Linux applications.
3. Builds the Si917 kernel module.
4. Verifies the generated binaries and kernel module.
5. Collects the build artifacts.

### 4.4. Linux Build Outputs

After a successful build:

```text
build/artifacts/
├── generic_command/
│   └── lib/
│       └── libgeneric_command.so
│
├── streaming/
│   └── streaming
│
├── dhcp/
│   └── dhcp_client
│
├── wifi_app/
│   ├── wifi_scan
│   └── wifi_connect
│
└── driver/
    └── [Si917 kernel module]
```

The generated files are available on the host machine because the repository is mounted into the Docker container.

## 5. Si917 Firmware Build

The firmware Docker image contains the Silicon Labs development environment, including:

- SLT CLI
- Simplicity SDK
- WiseConnect SDK
- GCC ARM Embedded
- CMake
- Ninja
- SLC CLI
- Simplicity Commander

SDK and toolchain versions are managed through `pkg.slt` and `pkg.lock`.

### 5.1. Build the Firmware Docker Image

Run from the repository root:

```bash
docker build \
    --platform linux/amd64 \
    -f ci/docker/firmware/Dockerfile \
    -t si917-firmware:local \
    .
```

### 5.2. Run the Firmware Build

```bash
docker run --rm \
    --platform linux/amd64 \
    -v "$PWD:/workspace" \
    -w /workspace \
    -e SILABS_PREINSTALLED=1 \
    si917-firmware:local \
    bash ci/scripts/firmware/build_firmware.sh /workspace/build/si917_staging
```

The build script automatically performs the following operations:

1. Prepares the Silicon Labs toolchain.
2. Applies custom WiseConnect SDK source overrides.
3. Prepares the staging directory.
4. Generates the CMake project using SLC.
5. Applies the custom linker script.
6. Copies custom application sources.
7. Configures the project using CMake.
8. Builds the firmware.
9. Verifies the generated firmware artifacts.

**Important:** Custom linker and source overrides are applied after SLC generation to prevent generated files from overwriting the custom implementations.

### 5.3. Firmware Build Outputs

After a successful build:

```text
build/si917_staging/cmake_gcc/build/base/
├── sl_si91x_ncp.out
├── sl_si91x_ncp.bin
├── sl_si91x_ncp.hex
├── sl_si91x_ncp.s37
├── sl_si91x_ncp.rps
└── sl_si91x_ncp_isp.bin
```

## 6. GitHub Actions CI/CD

The project uses two GitHub Actions workflows.

### 6.1. Linux and Firmware CI

Workflow file:

```text
.github/workflows/ci.yml
```

This workflow automatically builds and verifies both targets:

| Job | Runner | Build Target |
|---|---|---|
| `build-linux` | `ubuntu-24.04-arm` | Raspberry Pi Linux applications and Si917 driver |
| `build-firmware` | `ubuntu-24.04` | Si917 NCP firmware |

The workflow performs:

1. Checkout repository.
2. Build the required Docker image.
3. Run the corresponding build script.
4. Verify build outputs.
5. Upload build artifacts to GitHub Actions.

### 6.2. Docker Images CI

Workflow file:

```text
.github/workflows/docker-images.yml
```

This workflow builds and publishes the Docker images to GitHub Container Registry.

Images:

- Linux ARM64 build environment.
- Si917 firmware AMD64 build environment.

Docker images are published to GHCR when the workflow event permits publishing. Pull Request builds validate the images without publishing them.

### 6.3. View CI Results

1. Open the GitHub repository.
2. Navigate to the **Actions** tab.
3. Select the workflow run.
4. Inspect the Linux and firmware jobs.
5. Download build artifacts from the completed run.

GitHub Actions artifacts are retained for 7 days according to the current workflow configuration.

## 7. Docker Images

The two Docker images have separate responsibilities:

| Image | Purpose |
|---|---|
| Linux build image | Build Raspberry Pi Linux applications and kernel modules |
| Firmware build image | Generate Si917 firmware using Silicon Labs tools |

The images can be reused by local development environments or other CI workflows.

Published images are available through GitHub Container Registry:

```text
https://ghcr.io/truong5
```

Refer to the repository's GitHub Packages page for the available image names and tags.

## 8. Troubleshooting

### Docker Build Failure

Check Docker availability and build logs:

```bash
docker info
docker images
```

### Linux Kernel Header Mismatch

Check the expected kernel release:

```bash
make -s -C /usr/src/linux-headers-6.18.65+rpt-rpi-v8 kernelrelease
```

The expected release is:

```text
6.18.65+rpt-rpi-v8
```

### Firmware Dependency Issues

Check the Silicon Labs dependency configuration:

```text
pkg.slt
pkg.lock
```

Rebuild the firmware Docker image if the dependency configuration changes.

### Firmware Build Failure

Inspect the build output and generated staging directory:

```text
build/si917_staging/
```

Check the SLC generation, linker override, source copy, and CMake build steps.

## 9. References

- [GitHub Repository](https://github.com/truong5/Linux_Wi-Fi_Camera)
- [Docker Documentation](https://docs.docker.com/)
- [GitHub Actions Documentation](https://docs.github.com/en/actions)
- [GitHub Container Registry](https://docs.github.com/en/packages/working-with-a-github-packages-registry/working-with-the-container-registry)
- [Raspberry Pi Documentation](https://www.raspberrypi.com/documentation/)
- [Silicon Labs Documentation](https://docs.silabs.com/)

## 10. Contributors

| Contributor | Contributions |
|---|---|
| **Tung Do Thanh** | System design and software development |
| **Truong Pham Son** | CI/CD pipeline and Docker infrastructure |