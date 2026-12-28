#pragma once
#include "config.h"

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>
#include <string>
#include <vector>

struct ObjectDetection {
  bool found = false;
  int class_id = -1;           // COCO class ID (or the ID used by the exported model).
  float confidence = 0.0f;
  std::string area;
  cv::Rect box;                // Bounding box in full-frame pixel coordinates.
  std::string species;         // Set only when a bird is classified confidently.
  float speciesConfidence = 0.0f;
};

class Detector {
public:
  explicit Detector(const Config& cfg);
  std::vector<ObjectDetection> detectObjects(const cv::Mat& frame);
  void identifyBirdSpecies(const cv::Mat& frame, ObjectDetection& detection);

private:
  cv::dnn::Net net_;
  cv::dnn::Net birdNet_;
  const Config& cfg_;

  int birdInputSize_ = 320;
  std::string birdInputName_ = "image";
  std::string birdOutputName_ = "logits";
  std::vector<std::string> birdLabels_;

  std::vector<ObjectDetection> detectInRegion(const cv::Mat& region,
					      const std::string& areaName,
					      int offsetX, int offsetY);
  void loadBirdMetadata();
};
