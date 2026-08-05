# Build Instructions

## Windows (using Visual Studio)

### Step 1: Install Prerequisites

1. **Install Visual Studio 2019 or later** with C++ desktop development workload
2. **Install CMake**: Download from https://cmake.org/download/
3. **Install vcpkg** for dependencies:

```powershell
# Clone vcpkg
git clone https://github.com/Microsoft/vcpkg.git C:\vcpkg
cd C:\vcpkg

# Bootstrap
.\bootstrap-vcpkg.bat

# Integrate with Visual Studio
.\vcpkg integrate install

# Install Boost
.\vcpkg install boost-asio:x64-windows boost-system:x64-windows boost-thread:x64-windows
```

### Step 2: Build the Project

```powershell
# Navigate to project directory
cd d:\study\projects\load_balancer

# Create build directory
mkdir build
cd build

# Configure with CMake (pointing to vcpkg)
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake

# Build
cmake --build . --config Release

# Executable will be in: build\Release\api_gateway.exe
```

### Step 3: Run

```powershell
# Start backend servers first (in a separate terminal)
python test_servers\start_all.py

# Run the gateway (in another terminal)
cd d:\study\projects\load_balancer
.\build\Release\api_gateway.exe config\gateway_config.json
```

## Linux/Ubuntu

### Step 1: Install Prerequisites

```bash
sudo apt-get update
sudo apt-get install -y build-essential cmake libboost-all-dev python3
```

### Step 2: Build

```bash
cd /path/to/load_balancer

mkdir build && cd build
cmake ..
make -j$(nproc)

# Executable: build/api_gateway
```

### Step 3: Run

```bash
# Terminal 1: Start backends
python3 test_servers/start_all.py

# Terminal 2: Start gateway
./build/api_gateway config/gateway_config.json
```

## macOS

### Step 1: Install Prerequisites

```bash
# Install Homebrew if not already installed
/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"

# Install dependencies
brew install cmake boost python3
```

### Step 2: Build

```bash
cd /path/to/load_balancer

mkdir build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)
```

### Step 3: Run

```bash
# Terminal 1: Start backends
python3 test_servers/start_all.py

# Terminal 2: Start gateway
./build/api_gateway config/gateway_config.json
```

## Troubleshooting

### Boost Not Found

**Windows:**
```powershell
# Make sure vcpkg is integrated
C:\vcpkg\vcpkg integrate install

# Reinstall boost
C:\vcpkg\vcpkg install boost-asio:x64-windows boost-system:x64-windows boost-thread:x64-windows

# Configure with explicit path
cmake .. -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -DBOOST_ROOT=C:\vcpkg\installed\x64-windows
```

**Linux:**
```bash
# Install Boost manually
wget https://boostorg.jfrog.io/artifactory/main/release/1.79.0/source/boost_1_79_0.tar.gz
tar xzf boost_1_79_0.tar.gz
cd boost_1_79_0
./bootstrap.sh
sudo ./b2 install
```

### Port Already in Use

```powershell
# Windows - find what's using port 8080
netstat -ano | findstr :8080
# Kill the process
taskkill /PID <PID> /F

# Linux/Mac
lsof -i :8080
kill -9 <PID>
```

### Python Script Won't Run

```powershell
# Windows - ensure Python is in PATH
python --version

# If not found, use full path
C:\Python39\python.exe test_servers\start_all.py
```

## Verify Installation

```bash
# Test backend servers
curl http://localhost:5001/health
curl http://localhost:5002/health
curl http://localhost:5003/health

# Test gateway
curl http://localhost:8080/api/test
```

## Next Steps

After successful build:
1. Run the test suite: `python scripts/test_gateway.py`
2. Run benchmarks: `bash scripts/benchmark.sh` (Linux/Mac) or use `wrk`/`ab` directly
3. Check logs: `tail -f logs/gateway.log`
