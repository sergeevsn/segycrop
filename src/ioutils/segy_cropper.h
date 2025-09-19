#ifndef SEGY_CROPPER_H
#define SEGY_CROPPER_H

#include <vector>
#include <string>
#include <fstream>
#include <cstdint>
#include <stdexcept>

namespace ioutils {

/**
 * @brief Class for cropping SEGY files by traces and time samples
 * 
 * This class reads a SEGY file, extracts only the binary header metadata
 * (number of samples and sample interval), and crops the file based on
 * specified trace and time parameters. It treats traces and headers as
 * abstract data arrays without IBM/IEEE conversion.
 */
class SegyCropper {
public:
    /**
     * @brief Constructor that reads the input SEGY file metadata
     * @param input_path Path to the input SEGY file
     * @throws std::runtime_error if file cannot be opened or read
     */
    explicit SegyCropper(const std::string& input_path);
    
    /**
     * @brief Destructor
     */
    ~SegyCropper() = default;
    
    // Disable copy constructor and assignment operator
    SegyCropper(const SegyCropper&) = delete;
    SegyCropper& operator=(const SegyCropper&) = delete;
    
    /**
     * @brief Crop SEGY file and write to output file
     * @param output_path Path to the output SEGY file
     * @param start_trace Starting trace index (0-based)
     * @param end_trace Ending trace index (inclusive, 0-based)
     * @param trace_step Step for trace selection (1 = every trace, 2 = every other trace, etc.)
     * @param start_time_ms Starting time in milliseconds
     * @param end_time_ms Ending time in milliseconds
     * @return Structure containing output file statistics
     * @throws std::runtime_error if cropping or writing fails
     */
    struct OutputStats {
        size_t num_traces;
        size_t num_samples;
        double max_time_ms;
        double dt_ms;
    };
    
    OutputStats cropFile(const std::string& output_path,
                        size_t start_trace, size_t end_trace, size_t trace_step,
                        double start_time_ms, double end_time_ms);
    
    /**
     * @brief Get the number of traces in the input file
     * @return Number of traces
     */
    size_t getNumTraces() const { return num_traces_; }
    
    /**
     * @brief Get the number of samples per trace in the input file
     * @return Number of samples per trace
     */
    size_t getNumSamples() const { return num_samples_; }
    
    /**
     * @brief Get the sample interval in microseconds from binary header
     * @return Sample interval in microseconds
     */
    uint16_t getDtMicroseconds() const { return dt_us_; }

private:
    std::string input_path_;
    size_t num_traces_;
    size_t num_samples_;
    uint16_t dt_us_;  // Sample interval in microseconds
    
    std::vector<char> text_header_;      // 3200 bytes
    std::vector<char> binary_header_;    // 400 bytes
    
    // Helper functions
    uint16_t swapBytes16(uint16_t val) const;
    void readFileMetadata();
    void writeCroppedFile(const std::string& output_path,
                          size_t start_trace, size_t end_trace, size_t trace_step,
                          double start_time_ms, double end_time_ms);
    void copyTraceData(std::ifstream& input_file, std::ofstream& output_file,
                       size_t trace_index, size_t start_sample, size_t end_sample);
    void printProgressBar(const std::string& label, int current, int total, int width = 50) const;
};

} // namespace ioutils

#endif // SEGY_CROPPER_H
