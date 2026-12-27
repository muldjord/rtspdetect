#include "video.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

Video::Video(const Config& config)
    : config_(config)
{
}

Video::~Video()
{
    close();
}

bool Video::open()
{
    close();

    // Configure FFmpeg options before opening the stream.
    std::string options;

    if (config_.use_tcp) {
        options = "rtsp_transport;tcp";
    } else {
        options = "rtsp_transport;udp";
    }

    options += "|timeout;" +
        std::to_string(config_.rtsp_timeout_seconds * 1000000LL);

    setenv(
        "OPENCV_FFMPEG_CAPTURE_OPTIONS",
        options.c_str(),
        1
    );

    printf("Opening RTSP stream using OpenCV FFmpeg backend...\n");

    if (!capture_.open(config_.rtsp_url, cv::CAP_FFMPEG)) {
      printf("ERROR! RTSP stream could not be opened!\n");
        return false;
    }

    // Request a small buffer to reduce latency.
    // The FFmpeg backend may ignore this setting.
    capture_.set(cv::CAP_PROP_BUFFERSIZE, 1);

    {
        std::lock_guard<std::mutex> lock(mutex_);

        latest_frame_.release();
        frame_number_ = 0;
        last_read_number_ = 0;
    }

    running_ = true;

    reader_thread_ = std::thread(&Video::readerLoop, this);

    printf("RTSP stream opened successfully!\n");

    return true;
}

void Video::readerLoop()
{
  printf("Video render thread started.\n");

    while (running_) {
        cv::Mat frame;

        try {
            if (!capture_.read(frame) || frame.empty()) {
                if (running_) {
		  printf("RTSP: Failed to read frame.\n");
                }
                break;
            }
        }
        catch (const cv::Exception& e) {
	  printf("OpenCV video error: %s\n", e.what());
            break;
        }

        {
            std::lock_guard<std::mutex> lock(mutex_);

            // Only keep the newest frame.
            latest_frame_ = frame;
            ++frame_number_;
        }

        condition_.notify_one();
    }

    running_ = false;
    condition_.notify_all();

    printf("Video reader thread stopped.\n");
}

bool Video::read(cv::Mat& frame)
{
    std::unique_lock<std::mutex> lock(mutex_);

    condition_.wait(lock, [this]() {
        return frame_number_ != last_read_number_ || !running_;
    });

    if (frame_number_ != last_read_number_ &&
        !latest_frame_.empty()) {

        frame = latest_frame_.clone();
        last_read_number_ = frame_number_;

        return true;
    }

    return false;
}

void Video::close()
{
    running_ = false;
    condition_.notify_all();

    if (reader_thread_.joinable()) {
        reader_thread_.join();
    }

    if (capture_.isOpened()) {
        capture_.release();
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);

        latest_frame_.release();
        frame_number_ = 0;
        last_read_number_ = 0;
    }
}
