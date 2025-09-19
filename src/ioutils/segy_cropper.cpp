#include "segy_cropper.h"
#include <iostream>
#include <cstring>
#include <algorithm>
#include <iomanip>

namespace ioutils {

SegyCropper::SegyCropper(const std::string& input_path)
    : input_path_(input_path), num_traces_(0), num_samples_(0), dt_us_(0) {
    readFileMetadata();
}

void SegyCropper::readFileMetadata() {
    std::ifstream file(input_path_, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open input SEGY file: " + input_path_);
    }
    
    // Read text header (3200 bytes)
    text_header_.resize(3200);
    file.read(text_header_.data(), 3200);
    if (file.gcount() != 3200) {
        throw std::runtime_error("Failed to read text header");
    }
    
    // Read binary header (400 bytes)
    binary_header_.resize(400);
    file.read(binary_header_.data(), 400);
    if (file.gcount() != 400) {
        throw std::runtime_error("Failed to read binary header");
    }
    
    // Extract sample interval (dt) from binary header (offset 3216, 2 bytes)
    std::memcpy(&dt_us_, binary_header_.data() + 16, sizeof(dt_us_));
    dt_us_ = swapBytes16(dt_us_);
    
    if (dt_us_ == 0) {
        throw std::runtime_error("Sample interval (dt) is zero in binary header");
    }
    
    // Extract number of samples per trace (offset 3220, 2 bytes)
    uint16_t n_samples_per_trace;
    std::memcpy(&n_samples_per_trace, binary_header_.data() + 20, sizeof(n_samples_per_trace));
    n_samples_per_trace = swapBytes16(n_samples_per_trace);
    
    if (n_samples_per_trace == 0) {
        throw std::runtime_error("Number of samples per trace is zero in binary header");
    }
    
    num_samples_ = n_samples_per_trace;
    
    // Calculate number of traces
    const size_t trace_header_size = 240;
    const size_t trace_data_size = num_samples_ * sizeof(uint32_t);
    const size_t full_trace_size = trace_header_size + trace_data_size;
    
    file.seekg(0, std::ios::end);
    std::streampos file_size = file.tellg();
    file.seekg(3600); // Start of traces
    
    std::streamoff data_size = file_size - std::streamoff(3600);
    num_traces_ = static_cast<size_t>(data_size / full_trace_size);
    
    if (num_traces_ == 0) {
        throw std::runtime_error("No traces found in SEGY file");
    }
    
    file.close();
}

SegyCropper::OutputStats SegyCropper::cropFile(const std::string& output_path,
                                               size_t start_trace, size_t end_trace, size_t trace_step,
                                               double start_time_ms, double end_time_ms) {
    // Validate input parameters
    if (start_trace >= num_traces_) {
        throw std::runtime_error("Start trace index " + std::to_string(start_trace) + 
                               " is out of range (max: " + std::to_string(num_traces_ - 1) + ")");
    }
    
    if (end_trace >= num_traces_) {
        end_trace = num_traces_ - 1;
    }
    
    if (start_trace > end_trace) {
        throw std::runtime_error("Start trace index cannot be greater than end trace index");
    }
    
    if (trace_step == 0) {
        throw std::runtime_error("Trace step cannot be zero");
    }
    
    // Calculate time sample indices
    double dt_ms = dt_us_ * 1e-3; // Convert microseconds to milliseconds
    size_t start_sample = static_cast<size_t>(start_time_ms / dt_ms);
    size_t end_sample = static_cast<size_t>(end_time_ms / dt_ms);
    
    if (start_sample >= num_samples_) {
        throw std::runtime_error("Start time sample " + std::to_string(start_sample) + 
                               " is out of range (max: " + std::to_string(num_samples_ - 1) + ")");
    }
    
    if (end_sample >= num_samples_) {
        end_sample = num_samples_ - 1;
    }
    
    if (start_sample > end_sample) {
        throw std::runtime_error("Start time sample cannot be greater than end time sample");
    }
    
    // Calculate output statistics
    OutputStats stats;
    stats.num_traces = ((end_trace - start_trace) / trace_step) + 1;
    stats.num_samples = end_sample - start_sample + 1;
    stats.max_time_ms = (stats.num_samples - 1) * dt_ms; // Use original dt
    stats.dt_ms = dt_ms; // Keep original dt unchanged
    
    writeCroppedFile(output_path, start_trace, end_trace, trace_step,
                     start_time_ms, end_time_ms);
    
    return stats;
}

void SegyCropper::writeCroppedFile(const std::string& output_path,
                                   size_t start_trace, size_t end_trace, size_t trace_step,
                                   double start_time_ms, double end_time_ms) {
    std::ifstream input_file(input_path_, std::ios::binary);
    if (!input_file.is_open()) {
        throw std::runtime_error("Cannot open input SEGY file: " + input_path_);
    }
    
    std::ofstream output_file(output_path, std::ios::binary);
    if (!output_file.is_open()) {
        throw std::runtime_error("Cannot create output SEGY file: " + output_path);
    }
    
    // Calculate time sample indices
    double dt_ms = dt_us_ * 1e-3;
    size_t start_sample = static_cast<size_t>(start_time_ms / dt_ms);
    size_t end_sample = static_cast<size_t>(end_time_ms / dt_ms);
    
    // Calculate number of output samples
    size_t output_samples = end_sample - start_sample + 1;
    
    // Write text header (copy from input)
    output_file.write(text_header_.data(), text_header_.size());
    if (!output_file.good()) {
        throw std::runtime_error("Failed to write text header");
    }
    
    // Write binary header (copy from input, but update SamplesPerTrace)
    std::vector<char> binary_header_copy = binary_header_;
    
    // Update number of samples per trace (offset 3220, 2 bytes)
    // This should be the actual number of samples in the output file
    uint16_t n_samples = static_cast<uint16_t>(output_samples);
    n_samples = swapBytes16(n_samples);
    std::memcpy(binary_header_copy.data() + 20, &n_samples, sizeof(n_samples));
    
    output_file.write(binary_header_copy.data(), binary_header_copy.size());
    if (!output_file.good()) {
        throw std::runtime_error("Failed to write binary header");
    }
    
    // Write selected traces
    const size_t trace_header_size = 240;
    const size_t input_trace_data_size = num_samples_ * sizeof(uint32_t);
    const size_t input_full_trace_size = trace_header_size + input_trace_data_size;
    
    // Calculate total number of output traces for progress bar
    size_t total_output_traces = ((end_trace - start_trace) / trace_step) + 1;
    
    size_t output_trace_count = 0;
    for (size_t trace_idx = start_trace; trace_idx <= end_trace; trace_idx += trace_step) {
        // Seek to the trace in input file
        std::streampos trace_pos = 3600 + trace_idx * input_full_trace_size;
        input_file.seekg(trace_pos);
        
        // Read and write trace header
        std::vector<char> trace_header(trace_header_size);
        input_file.read(trace_header.data(), trace_header_size);
        if (input_file.gcount() != trace_header_size) {
            throw std::runtime_error("Failed to read trace header " + std::to_string(trace_idx));
        }
        
        output_file.write(trace_header.data(), trace_header_size);
        if (!output_file.good()) {
            throw std::runtime_error("Failed to write trace header " + std::to_string(output_trace_count));
        }
        
        // Copy selected samples from trace data
        copyTraceData(input_file, output_file, trace_idx, start_sample, end_sample);
        
        output_trace_count++;
        
        // Show progress bar
        printProgressBar("Writing traces", output_trace_count, total_output_traces);
    }
    
    input_file.close();
    output_file.close();
}

void SegyCropper::copyTraceData(std::ifstream& input_file, std::ofstream& output_file,
                                size_t trace_index, size_t start_sample, size_t end_sample) {
    const size_t input_trace_data_size = num_samples_ * sizeof(uint32_t);
    
    // Seek to the start of trace data
    std::streampos trace_data_start = 3600 + trace_index * (240 + input_trace_data_size) + 240;
    input_file.seekg(trace_data_start);
    
    // Skip to start sample
    input_file.seekg(start_sample * sizeof(uint32_t), std::ios::cur);
    
    // Copy selected samples (all samples from start to end)
    for (size_t sample_idx = start_sample; sample_idx <= end_sample; sample_idx++) {
        uint32_t sample_data;
        input_file.read(reinterpret_cast<char*>(&sample_data), sizeof(sample_data));
        
        if (input_file.gcount() != sizeof(sample_data)) {
            throw std::runtime_error("Failed to read sample " + std::to_string(sample_idx) + 
                                   " from trace " + std::to_string(trace_index));
        }
        
        output_file.write(reinterpret_cast<const char*>(&sample_data), sizeof(sample_data));
        if (!output_file.good()) {
            throw std::runtime_error("Failed to write sample " + std::to_string(sample_idx) + 
                                   " from trace " + std::to_string(trace_index));
        }
    }
}

uint16_t SegyCropper::swapBytes16(uint16_t val) const {
    return (val << 8) | (val >> 8);
}

void SegyCropper::printProgressBar(const std::string& label, int current, int total, int width) const {
    if (total == 0) return;

    // Используем double для большей точности и добавляем 0.5 для правильного математического округления
    double progress = static_cast<double>(current) / total;
    int bar_width = static_cast<int>(progress * width + 0.5);

    std::cout << "\r" // Возврат каретки
              << std::left << std::setw(30) << label // Устанавливаем фиксированную ширину метки и выравниваем по левому краю
              << ": [";

    for (int i = 0; i < width; ++i) {
        std::cout << (i < bar_width ? '#' : '.');
    }
    std::cout << "] " 
              << std::right << std::setw(3) << static_cast<int>(progress * 100.0) << "%" // Фиксированная ширина для процентов
              << " (" << current << "/" << total << ")"
              << std::flush; // Принудительный сброс буфера в консоль

    // Перевод строки только ПОСЛЕ финального вывода
    if (current >= total) {
        std::cout << std::endl;
    }
}

} // namespace ioutils
