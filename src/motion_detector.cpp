#include "motion_detector.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

MotionDetector::MotionDetector(const Config& config)
  : config_(config)
{
}

void MotionDetector::reset()
{
  previousGray_.clear();
}

bool MotionDetector::detectRegion(const cv::Mat& region,
                                  const std::string& areaName)
{
  if(region.empty()) return false;

  cv::Mat gray;
  cv::cvtColor(region, gray, cv::COLOR_BGR2GRAY);

  // Resize to keep motion analysis inexpensive while preserving aspect ratio.
  constexpr int maxDimension = 320;
  const int largestDimension = std::max(gray.cols, gray.rows);

  if(largestDimension > maxDimension) {
    const double scale =
      static_cast<double>(maxDimension) / largestDimension;

    cv::Mat small;
    cv::resize(gray, small, cv::Size(), scale, scale, cv::INTER_AREA);
    gray = std::move(small);
  }

  cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);

  auto previous = previousGray_.find(areaName);

  // The first frame establishes the reference image.
  if(previous == previousGray_.end() ||
     previous->second.size() != gray.size()) {
    previousGray_[areaName] = gray.clone();
    return false;
  }

  // Compare the current frame with the previous frame.
  cv::Mat difference;
  cv::absdiff(previous->second, gray, difference);

  cv::Mat changed;
  cv::threshold(difference, changed,
                config_.motion_pixel_threshold,
                255, cv::THRESH_BINARY);

  // Remove isolated sensor/compression noise.
  const cv::Mat kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));

  cv::morphologyEx(changed, changed, cv::MORPH_OPEN, kernel);

  const int changedPixels = cv::countNonZero(changed);
  const double changedPercent =
    100.0 * static_cast<double>(changedPixels) /
    static_cast<double>(gray.total());

  printf("Motion percentage in %s: %f\n", areaName.c_str(), changedPercent);
  
  // Always advance the reference frame, even when motion is detected.
  previousGray_[areaName] = gray.clone();

  return changedPercent >= config_.motion_min_changed_percent;
}

bool MotionDetector::detect(const cv::Mat& frame, std::string* detectedArea)
{
  if(detectedArea) detectedArea->clear();
  if(frame.empty()) return false;

  bool motionFound = false;

  if(config_.motionAreas.empty()) {
    motionFound = detectRegion(frame, "full_frame");

    if(motionFound && detectedArea) {
      *detectedArea = "full_frame";
    }

    return motionFound;
  }

  // Evaluate every configured area on every call.
  for(const auto& area : config_.motionAreas) {
    const cv::Rect roi(area.x, area.y, area.w, area.h);

    if(roi.x < 0 || roi.y < 0 ||
       roi.width <= 0 || roi.height <= 0 ||
       roi.x + roi.width > frame.cols ||
       roi.y + roi.height > frame.rows) {
      continue;
    }

    if(detectRegion(frame(roi), area.name)) {
      if(!motionFound && detectedArea) {
        *detectedArea = area.name;
      }

      motionFound = true;
    }
  }

  return motionFound;
}
