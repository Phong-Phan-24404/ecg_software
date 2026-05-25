#!/usr/bin/env bash
#
# setup_kv260_env.sh
# 
# Environment preparation script for ECG Signal Processing & AI Classification
# on Kria KV260 or similar Linux systems with Vitis AI support.
#
# Usage:
#   chmod +x scripts/setup_kv260_env.sh
#   ./scripts/setup_kv260_env.sh
#   ./scripts/build_kv260.sh
#
# This script:
#   - Updates system packages
#   - Installs build and Qt5 dependencies
#   - Checks for Vitis AI runtime and header files
#   - Detects the Linux/Kria environment as much as possible
#   - Is safe to run multiple times
#
# Exit codes:
#   0 = Success, all required components are installed
#   1 = Missing required dependencies or Vitis AI components
#   2 = Unsupported operating system
#

set -euo pipefail

#=============================================================================
# Globals and Helper Functions
#=============================================================================

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
VITIS_AI_OPTIONAL=0  # Set to 1 if Vitis AI components are critical

# Print status messages
print_status() {
    echo "[INFO] $*" >&2
}

print_success() {
    echo "[OK] $*" >&2
}

print_warning() {
    echo "[WARN] $*" >&2
}

print_error() {
    echo "[ERROR] $*" >&2
}

#=============================================================================
# Detect Operating System
#=============================================================================

print_status "Detecting operating system..."

if [[ ! -f /etc/os-release ]]; then
    print_error "Cannot detect OS: /etc/os-release not found"
    exit 2
fi

source /etc/os-release

OS_NAME="${ID:-unknown}"
OS_VERSION="${VERSION_ID:-unknown}"

print_status "Detected OS: ${OS_NAME} ${OS_VERSION}"

# Detect Kria/Linux environment
if [[ -f /etc/xilinx-version ]] || grep -qi "kria\|xilinx" /proc/cpuinfo 2>/dev/null || [[ -f /proc/device-tree/model ]]; then
    KRIA_DETECTED=1
    print_status "Kria KV260 or similar Xilinx platform detected"
else
    KRIA_DETECTED=0
    print_warning "Kria KV260 platform not clearly detected - proceeding with generic Linux setup"
fi

# Validate OS is Debian/Ubuntu based
case "${OS_NAME}" in
    debian|ubuntu|raspbian)
        print_status "Using apt-based package manager"
        ;;
    *)
        print_error "Unsupported OS: ${OS_NAME}. This script supports Debian/Ubuntu-based systems."
        exit 2
        ;;
esac

#=============================================================================
# Update Package Lists
#=============================================================================

print_status "Updating package lists..."
sudo apt-get update || {
    print_error "Failed to update package lists"
    exit 1
}
print_success "Package lists updated"

#=============================================================================
# Core Build Dependencies
#=============================================================================

print_status "Installing core build dependencies..."

CORE_PACKAGES=(
    "build-essential"
    "cmake"
    "pkg-config"
    "git"
)

for pkg in "${CORE_PACKAGES[@]}"; do
    if dpkg -l | grep -q "^ii  ${pkg}"; then
        print_status "${pkg}: already installed"
    else
        print_status "Installing ${pkg}..."
        sudo apt-get install -y "${pkg}" || {
            print_error "Failed to install ${pkg}"
            exit 1
        }
    fi
done

print_success "Core build dependencies installed"

#=============================================================================
# Qt5 Development Packages
#=============================================================================

print_status "Installing Qt5 development packages..."

QT5_PACKAGES=(
    "qtbase5-dev"
    "libqt5serialport5-dev"
    "libqt5printsupport5-dev"
)

for pkg in "${QT5_PACKAGES[@]}"; do
    if dpkg -l | grep -q "^ii  ${pkg}"; then
        print_status "${pkg}: already installed"
    else
        print_status "Installing ${pkg}..."
        sudo apt-get install -y "${pkg}" || {
            print_warning "Failed to install ${pkg}, attempting alternative package name..."
            # Try without -dev suffix for some packages
            alt_pkg="${pkg%-dev}"
            sudo apt-get install -y "${alt_pkg}" || {
                print_error "Failed to install both ${pkg} and ${alt_pkg}"
                exit 1
            }
        }
    fi
done

print_success "Qt5 development packages installed"

#=============================================================================
# Vitis AI Runtime and Headers (KV260-specific)
#=============================================================================

print_status "Checking for Vitis AI runtime and headers..."

VITIS_AI_FOUND=1
VITIS_AI_COMPONENTS_MISSING=0

# Check for Vitis AI runtime library
if ldconfig -p 2>/dev/null | grep -q "libvart-runner"; then
    print_success "libvart-runner found in system library path"
else
    print_warning "libvart-runner not found - Vitis AI DPU runtime may not be installed"
    VITIS_AI_FOUND=0
    VITIS_AI_COMPONENTS_MISSING=1
fi

# Check for Vitis AI XIR library
if ldconfig -p 2>/dev/null | grep -q "libxir"; then
    print_success "libxir found in system library path"
else
    print_warning "libxir not found - Vitis AI XIR library may not be installed"
    VITIS_AI_FOUND=0
    VITIS_AI_COMPONENTS_MISSING=1
fi

# Check for Vitis AI header files
if [[ -d /usr/include/vart ]]; then
    print_success "Vitis AI headers found at /usr/include/vart"
else
    print_warning "Vitis AI headers not found at /usr/include/vart"
    VITIS_AI_FOUND=0
fi

if [[ -d /usr/include/xir ]]; then
    print_success "XIR headers found at /usr/include/xir"
else
    print_warning "XIR headers not found at /usr/include/xir"
    VITIS_AI_FOUND=0
fi

# Attempt to install Vitis AI packages if not found and on Kria
if [[ ${VITIS_AI_COMPONENTS_MISSING} -eq 1 ]] && [[ ${KRIA_DETECTED} -eq 1 ]]; then
    print_status "Attempting to install Vitis AI runtime packages..."
    
    # Try common Vitis AI package names
    VITIS_AI_PACKAGES=(
        "vitis-ai-runtime"
        "libvart-runner"
        "libxir"
    )
    
    for pkg in "${VITIS_AI_PACKAGES[@]}"; do
        if apt-cache search "^${pkg}$" >/dev/null 2>&1; then
            print_status "Installing ${pkg}..."
            sudo apt-get install -y "${pkg}" || {
                print_warning "Failed to install ${pkg}"
            }
        else
            print_warning "Package ${pkg} not found in apt repository"
        fi
    done
fi

#=============================================================================
# Summary and Validation
#=============================================================================

print_status "Validating installation..."

# Check cmake
if command -v cmake &>/dev/null; then
    CMAKE_VERSION=$(cmake --version | head -1)
    print_success "${CMAKE_VERSION}"
else
    print_error "cmake not found"
    exit 1
fi

# Check C++ compiler
if command -v g++ &>/dev/null; then
    GPP_VERSION=$(g++ --version | head -1)
    print_success "${GPP_VERSION}"
else
    print_error "g++ not found"
    exit 1
fi

# Check Qt5
if pkg-config --modversion Qt5Core 2>/dev/null; then
    QT5_VERSION=$(pkg-config --modversion Qt5Core)
    print_success "Qt5Core version: ${QT5_VERSION}"
else
    print_error "Qt5Core pkg-config not found"
    exit 1
fi

# Final Vitis AI check
if [[ ${VITIS_AI_FOUND} -eq 1 ]]; then
    print_success "Vitis AI runtime and headers are available"
    print_success "DPU acceleration will be supported (compile with: ./scripts/build_kv260.sh)"
elif [[ ${VITIS_AI_OPTIONAL} -eq 1 ]]; then
    print_error "Vitis AI components not found on KV260"
    print_error "Please install Vitis AI runtime from Xilinx repositories"
    exit 1
else
    print_warning "Vitis AI runtime and headers not fully available"
    print_warning "DPU acceleration will not be available"
    print_warning "For full Vitis AI support, install: sudo apt-get install vitis-ai-runtime"
    print_status "You can still build and run with CPU-based inference: ./scripts/build_wsl.sh"
fi

#=============================================================================
# Next Steps
#=============================================================================

cat >&2 <<'EOF'

[OK] Environment setup complete!

Next steps:

1. To build with Vitis AI DPU support (KV260):
   ./scripts/build_kv260.sh

2. To build without DPU support (WSL or CPU-only):
   ./scripts/build_wsl.sh

3. After building, run the application:
   ./build-kv260/ECGWSL    (for KV260 with DPU)
   ./build/ECGWSL          (for WSL/CPU-only)

For more information, see README.md

EOF

exit 0
