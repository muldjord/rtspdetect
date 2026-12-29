#pragma once

#include "config.h"

#include <opencv2/core.hpp>
#include <map>
#include <string>

class MotionDetector {
public:
  explicit MotionDetector(const Config& config);

  // Checks every configured area. Returns true if any area contains motion.
  // If detectedArea is supplied, it receives the first area that triggered.
  bool detect(const cv::Mat& frame, std::string* detectedArea = nullptr);

  // Call after reconnecting to the camera so the first frame is used only
  // to initialise the background reference.
  void reset();

private:
  bool detectRegion(const cv::Mat& region, const std::string& areaName);

  const Config& config_;
  std::map<std::string, cv::Mat> previousGray_;
};
