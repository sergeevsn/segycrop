#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <stdexcept>
#include <iomanip>
#include <cmath>
#include "src/ioutils/segy_cropper.h"

struct CropParameters {
    std::string input_file;
    std::string output_file;
    size_t trace_start = 0;
    size_t trace_end = 0;
    size_t trace_step = 1;
    double time_start_ms = 0.0;
    double time_end_ms = 0.0;
};

void printUsage(const char* program_name) {
    std::cout << "Usage: " << program_name << " <input_file.sgy> [output_file.sgy] <trace_start>:<trace_end>[:<trace_step>] <time_start>:<time_end>\n";
    std::cout << "       " << program_name << " <input_file.sgy>                     # Show file information only\n";
    std::cout << "\n";
    std::cout << "Arguments:\n";
    std::cout << "  input_file.sgy     - Input SEG-Y file\n";
    std::cout << "  output_file.sgy    - Output SEG-Y file (optional, auto-generated if not specified)\n";
    std::cout << "  trace_start:end    - Trace range (1-based indices, 0 means 1)\n";
    std::cout << "  trace_step         - Trace step (optional, default: 1)\n";
    std::cout << "  time_start:end     - Time range in milliseconds\n";
    std::cout << "\n";
    std::cout << "Examples:\n";
    std::cout << "  " << program_name << " input.sgy                                # Show file information\n";
    std::cout << "  " << program_name << " input.sgy 0:100 0:1000                   # Auto-generates input_crop.sgy (0 means 1)\n";
    std::cout << "  " << program_name << " input.sgy output.sgy 1:100 0:1000         # Uses specified output file\n";
    std::cout << "  " << program_name << " input.sgy 0:100:2 0:1000                 # With trace step, auto-generated output\n";
    std::cout << "  " << program_name << " data/test.sgy 10:50 100:500              # Partial range\n";
}

std::vector<std::string> splitString(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;
    
    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }
    
    return tokens;
}

std::string generateOutputFilename(const std::string& input_file) {
    // Find the last dot in the filename
    size_t last_dot = input_file.find_last_of('.');
    
    if (last_dot == std::string::npos) {
        // No extension found, just append _crop.sgy
        return input_file + "_crop.sgy";
    }
    
    // Replace extension with _crop.sgy
    return input_file.substr(0, last_dot) + "_crop.sgy";
}

CropParameters parseArguments(int argc, char* argv[]) {
    if (argc < 2) {
        throw std::invalid_argument("Insufficient arguments");
    }
    
    // Special case: only input file specified - just show file info
    if (argc == 2) {
        CropParameters params;
        params.input_file = argv[1];
        params.output_file = ""; // Empty output file indicates info-only mode
        return params;
    }
    
    if (argc < 4) {
        throw std::invalid_argument("Insufficient arguments");
    }
    
    CropParameters params;
    params.input_file = argv[1];
    
    // Check if output file is provided (argc >= 5 means output file is specified)
    if (argc >= 5) {
        params.output_file = argv[2];
        // Parse trace parameters from argv[3]
        std::vector<std::string> trace_tokens = splitString(argv[3], ':');
    } else {
        // Generate output filename from input filename
        params.output_file = generateOutputFilename(params.input_file);
        // Parse trace parameters from argv[2]
        std::vector<std::string> trace_tokens = splitString(argv[2], ':');
    }
    
    // Parse trace parameters
    std::vector<std::string> trace_tokens = splitString(argc >= 5 ? argv[3] : argv[2], ':');
    if (trace_tokens.size() < 2) {
        throw std::invalid_argument("Invalid trace range format. Use start:end[:step]");
    }
    
    try {
        // Convert 1-based trace indices to 0-based
        long trace_start_raw = std::stol(trace_tokens[0]);
        long trace_end_raw = std::stol(trace_tokens[1]);
        
        if (trace_start_raw < 0) {
            throw std::invalid_argument("Trace start cannot be negative");
        }
        if (trace_end_raw < 0) {
            throw std::invalid_argument("Trace end cannot be negative");
        }
        
        // Convert 1-based user input to 0-based internal representation
        // User says 0:100, we interpret as 1:100 (first to 100th trace)
        if (trace_start_raw == 0) trace_start_raw = 1;
        if (trace_end_raw == 0) trace_end_raw = 1;
        
        params.trace_start = static_cast<size_t>(trace_start_raw - 1);
        params.trace_end = static_cast<size_t>(trace_end_raw - 1);
        
        if (trace_tokens.size() > 2) {
            params.trace_step = std::stoul(trace_tokens[2]);
        }
    } catch (const std::exception& e) {
        throw std::invalid_argument("Invalid trace parameters: " + std::string(e.what()));
    }
    
    // Parse time parameters
    std::vector<std::string> time_tokens = splitString(argc >= 5 ? argv[4] : argv[3], ':');
    if (time_tokens.size() < 2) {
        throw std::invalid_argument("Invalid time range format. Use start:end");
    }
    
    try {
        params.time_start_ms = std::stod(time_tokens[0]);
        params.time_end_ms = std::stod(time_tokens[1]);
    } catch (const std::exception& e) {
        throw std::invalid_argument("Invalid time parameters: " + std::string(e.what()));
    }
    
    // Validate parameters
    if (params.trace_step == 0) {
        throw std::invalid_argument("Trace step cannot be zero");
    }
    
    return params;
}

void adjustParameters(CropParameters& params, const ioutils::SegyCropper& cropper) {
    // Adjust trace parameters (params are 0-based)
    size_t max_traces = cropper.getNumTraces();
    
    // Adjust to file bounds
    if (params.trace_start >= max_traces) {
        params.trace_start = 0;
    }
    if (params.trace_end >= max_traces) {
        params.trace_end = max_traces - 1;
    }
    if (params.trace_start > params.trace_end) {
        std::swap(params.trace_start, params.trace_end);
    }
    
    // Adjust time parameters
    double dt_ms = cropper.getDtMicroseconds() * 1e-3; // Convert microseconds to milliseconds
    double max_time_ms = (cropper.getNumSamples() - 1) * dt_ms;
    
    if (params.time_start_ms < 0) {
        params.time_start_ms = 0;
    }
    if (params.time_start_ms > max_time_ms) {
        params.time_start_ms = 0;
    }
    if (params.time_end_ms > max_time_ms) {
        params.time_end_ms = max_time_ms;
    }
    if (params.time_start_ms > params.time_end_ms) {
        std::swap(params.time_start_ms, params.time_end_ms);
    }
    
    // No time step adjustment needed - we removed time_step parameter
}

void printCropHeader(const CropParameters& params) {
    std::cout << "Cropping file " << params.input_file << " into " << params.output_file << " with parameters:\n";
    std::cout << "  Traces: " << (params.trace_start + 1) << " to " << (params.trace_end + 1)
              << " (step " << params.trace_step << ")\n";
    std::cout << "  Time: " << std::fixed << std::setprecision(2) 
              << params.time_start_ms << " to " << params.time_end_ms << " ms\n";
    std::cout << "\n";
}

void printInputFileInfo(const ioutils::SegyCropper& cropper) {
    double max_time_ms = (cropper.getNumSamples() - 1) * cropper.getDtMicroseconds() * 1e-3;
    double dt_ms = cropper.getDtMicroseconds() * 1e-3;
    
    std::cout << "Input file statistics: " << cropper.getNumTraces() << " traces, "
              << "max time = " << std::fixed << std::setprecision(2) << max_time_ms 
              << " ms, dt = " << dt_ms << " ms.\n\n";
}

void printOutputFileInfo(const ioutils::SegyCropper::OutputStats& stats) {
    std::cout << "Output file statistics: " << stats.num_traces << " traces, "
              << "max time = " << std::fixed << std::setprecision(2) << stats.max_time_ms 
              << " ms, dt = " << stats.dt_ms << " ms.\n";
}

int main(int argc, char* argv[]) {
    try {
        // Parse command line arguments
        CropParameters params = parseArguments(argc, argv);
        
        // Create cropper and read file metadata
        ioutils::SegyCropper cropper(params.input_file);
        
        // Print input file statistics
        printInputFileInfo(cropper);
        
        // If only input file was specified, just show info and exit
        if (params.output_file.empty()) {
            return 0;
        }
        
        // Adjust parameters to fit file bounds
        adjustParameters(params, cropper);
        
        // Print crop header with adjusted parameters
        printCropHeader(params);
        
        // Perform cropping
        ioutils::SegyCropper::OutputStats output_stats = cropper.cropFile(params.output_file,
                        params.trace_start, params.trace_end, params.trace_step,
                        params.time_start_ms, params.time_end_ms);
        
        // Print output file statistics
        printOutputFileInfo(output_stats);
        
    } catch (const std::invalid_argument& e) {
        std::cerr << "Error: " << e.what() << "\n\n";
        printUsage(argv[0]);
        return 1;
    } catch (const std::runtime_error& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Unexpected error: " << e.what() << "\n";
        return 1;
    }
    
    return 0;
}
