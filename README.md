# SEGYCROP - SEG-Y File Cropping Utility

A command-line utility for cropping seismic data in SEG-Y format by traces and time samples.

## Features

- Crop SEG-Y files by trace range and time range
- Preserve original file structure and headers
- Support for trace and time step parameters
- Automatic parameter adjustment to fit file bounds
- No data conversion (treats data as raw arrays)

## Building

### Prerequisites

- CMake 3.10 or higher
- C++11 compatible compiler (GCC, Clang, MSVC)

### Build Instructions

```bash
# Clone or download the project
cd segycrop

# Build using the provided script
./build.sh

# Or build manually
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

The executable will be created at `build/segycrop`.

## Usage

```bash
segycrop <input_file.sgy> [output_file.sgy] <trace_start>:<trace_end>[:<trace_step>] <time_start>:<time_end>
```

### Arguments

- `input_file.sgy` - Input SEG-Y file
- `output_file.sgy` - Output SEG-Y file (optional, auto-generated if not specified)
- `trace_start:end` - Trace range (1-based indices, 0 means 1)
- `trace_step` - Trace step (optional, default: 1)
- `time_start:end` - Time range in milliseconds

### Examples

```bash
# Show file information only
./build/segycrop input.sgy                                 # Show file information

# Basic cropping with auto-generated output file
./build/segycrop input.sgy 1:100 0:1000                    

# With specified output file
./build/segycrop input.sgy output.sgy 1:100 0:1000

# With trace step: every 2nd trace
./build/segycrop input.sgy 1:100:2 0:1000                  # Creates input_crop.sgy

# Partial range: traces 10-50, time 100-500ms
./build/segycrop data/test.sgy 10:50 100:500               # Creates data/test_crop.sgy
```

## Behavior

- **Parameter bounds**: If specified ranges exceed file bounds, they're automatically adjusted
- **Data preservation**: Trace headers and sample data are copied as-is without conversion
- **Time sampling**: All samples within the specified time range are included (no decimation)
- **Original dt preserved**: The sample interval (dt) remains unchanged in the output file

## File Structure

```
segycrop/
├── main.cpp                 # Main application
├── src/ioutils/
│   ├── segy_cropper.h      # SegyCropper class header
│   └── segy_cropper.cpp    # SegyCropper class implementation
├── CMakeLists.txt          # CMake build configuration
├── build.sh                # Build script
└── README.md               # This file
```

## Technical Details

- **C++11** standard
- **No external dependencies** (only standard library)
- **Memory efficient** (streams data without loading entire file)
- **Cross-platform** (Linux, Windows, macOS)

## License

This project is provided as-is for educational and research purposes.
