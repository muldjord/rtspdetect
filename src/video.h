#pragma once

#include "config.hpp"
#include <opencv2/opencv.hpp>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>

class Video {
public:
    explicit Video(const Config& config);
    ~Video();

    Video(const Video&) = delete;
    Video& operator=(const Video&) = delete;

    bool open();
    bool read(cv::Mat& frame);
    void close();

private:
    void readerLoop();

    Config config_;
    cv::VideoCapture capture_;

    std::thread reader_thread_;
    std::atomic<bool> running_{false};

    std::mutex mutex_;
    std::condition_variable condition_;

    cv::Mat latest_frame_;

    unsigned long long frame_number_ = 0;
    unsigned long long last_read_number_ = 0;
};
