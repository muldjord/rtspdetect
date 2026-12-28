#include "detector.h"

#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <stdexcept>
#include <vector>

Detector::Detector(const Config& cfg) : cfg_(cfg) {
  net_ = cv::dnn::readNetFromONNX(cfg_.onnx_model_path);
  if(net_.empty()) {
    throw std::runtime_error("Could not load YOLO ONNX model: " + cfg_.onnx_model_path);
  }

  net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
  net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
  cv::setNumThreads(2);

  if(cfg_.onnx_bird_species_enabled) {
    if(!std::ifstream(cfg_.onnx_bird_species_model_path)) {
      throw std::runtime_error("Bird species model not found. Set bird_species_enabled=false or provide: " +
			       cfg_.onnx_bird_species_model_path);
    }
    if(!std::ifstream(cfg_.onnx_bird_species_metadata_path)) {
      throw std::runtime_error("Bird species metadata not found: " + cfg_.onnx_bird_species_metadata_path);
    }

    birdNet_ = cv::dnn::readNetFromONNX(cfg_.onnx_bird_species_model_path);
    if(birdNet_.empty()) {
      throw std::runtime_error("Could not load bird species ONNX model: " + cfg_.onnx_bird_species_model_path);
    }

    birdNet_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
    birdNet_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
    loadBirdMetadata();
    std::printf("Bird species classifier loaded (%zu labels)\n", birdLabels_.size());
  }
}

void Detector::loadBirdMetadata() {
  cv::FileStorage fs(cfg_.onnx_bird_species_metadata_path,
		     cv::FileStorage::READ | cv::FileStorage::FORMAT_JSON);
  if(!fs.isOpened()) {
    throw std::runtime_error("Cannot read bird metadata JSON: " +
			     cfg_.onnx_bird_species_metadata_path);
  }

  cv::FileNode input = fs["input"];
  if(!input.empty()) {
    if(!input["size"].empty()) input["size"] >> birdInputSize_;
    if(!input["name"].empty()) input["name"] >> birdInputName_;
  }

  cv::FileNode output = fs["output"];
  if(!output.empty() && !output["name"].empty()) {
    output["name"] >> birdOutputName_;
  }

  cv::FileNode labels = fs["labels"];
  if(labels.empty() || !labels.isSeq()) {
    throw std::runtime_error("Bird metadata has no labels array");
  }

  for(auto it = labels.begin(); it != labels.end(); ++it) {
    std::vector<std::string> names;
    (*it) >> names;
    if(names.size() >= 2) birdLabels_.push_back(names[1]);
    else if(!names.empty()) birdLabels_.push_back(names[0]);
    else birdLabels_.push_back("unknown");
  }

  if(birdInputSize_ <= 0 || birdLabels_.empty()) {
    throw std::runtime_error("Bird metadata is missing input size or labels");
  }
}

std::vector<ObjectDetection> Detector::detectInRegion(const cv::Mat& region,
						      const std::string& areaName,
						      int offsetX, int offsetY) {
  std::vector<ObjectDetection> detectedObjects;
  if(region.empty()) return detectedObjects;

  // Letterbox while preserving the original aspect ratio.
  const float scale = std::min(static_cast<float>(cfg_.onnx_input_width) / static_cast<float>(region.cols),
			       static_cast<float>(cfg_.onnx_input_height) / static_cast<float>(region.rows));

  const int resizedWidth = std::max(1, static_cast<int>(std::round(region.cols * scale)));
  const int resizedHeight = std::max(1, static_cast<int>(std::round(region.rows * scale)));
  const int padLeft = (cfg_.onnx_input_width - resizedWidth) / 2;
  const int padTop = (cfg_.onnx_input_height - resizedHeight) / 2;

  cv::Mat resized;
  cv::resize(region, resized, cv::Size(resizedWidth, resizedHeight), 0, 0, cv::INTER_LINEAR);

  cv::Mat letterboxed(cfg_.onnx_input_height, cfg_.onnx_input_width, CV_8UC3,
		      cv::Scalar(114, 114, 114));
  resized.copyTo(letterboxed(cv::Rect(padLeft, padTop, resizedWidth, resizedHeight)));

  cv::Mat blob = cv::dnn::blobFromImage(letterboxed, 1.0 / 255.0,
					cv::Size(cfg_.onnx_input_width, cfg_.onnx_input_height),
					cv::Scalar(), true, false);

  net_.setInput(blob);

  std::vector<cv::Mat> outputs;
  net_.forward(outputs, net_.getUnconnectedOutLayersNames());
  if(outputs.empty() || outputs[0].empty()) return detectedObjects;

  // Standard Ultralytics YOLO26 ONNX export (nms=None):
  // [1, 84, N] or [1, N, 84] = [cx, cy, width, height, 80 class scores].
  // There is no separate objectness score in this output.
  cv::Mat out = outputs[0];
  if(out.type() != CV_32F) out.convertTo(out, CV_32F);
  if(!out.isContinuous()) out = out.clone();

  bool featureFirst = false;
  int count = 0;
  int featureCount = 0;

  if(out.dims == 3) {
    if(out.size[1] == 84) {
      featureCount = out.size[1];
      count = out.size[2];
      featureFirst = true;
    } else if(out.size[2] == 84) {
      count = out.size[1];
      featureCount = out.size[2];
    } else {
      throw std::runtime_error("Unsupported YOLO26 output shape. Expected [1,84,N] or [1,N,84].");
    }
  } else if(out.dims == 2) {
    if(out.rows == 84) {
      featureCount = out.rows;
      count = out.cols;
      featureFirst = true;
    } else if(out.cols == 84) {
      count = out.rows;
      featureCount = out.cols;
    } else {
      throw std::runtime_error("Unsupported YOLO26 output shape. Expected [84,N] or [N,84].");
    }
  } else {
    throw std::runtime_error("Unsupported YOLO26 output rank. Expected a 2D or 3D tensor.");
  }

  constexpr int boxFeatures = 4;
  const int classCount = featureCount - boxFeatures;
  if(classCount <= 0 || count <= 0) {
    throw std::runtime_error("Invalid YOLO26 output dimensions.");
  }

  const float* values = out.ptr<float>();
  const auto valueAt = [&](int detectionIndex, int featureIndex) -> float {
    if(featureFirst) {
      return values[featureIndex * count + detectionIndex];
    }
    return values[detectionIndex * featureCount + featureIndex];
  };

  struct Candidate {
    cv::Rect box;
    float confidence;
    int classId;
  };

  std::vector<Candidate> candidates;
  candidates.reserve(static_cast<size_t>(count));

  // Decode predictions and group them by class. Grouping is important:
  // class-aware NMS must not allow a person to suppress an overlapping dog, etc.
  std::map<int, std::vector<int>> candidatesByClass;

  for(int i = 0; i < count; ++i) {
    int classId = -1;
    float confidence = -1.0f;

    for(int c = 0; c < classCount; ++c) {
      const float score = valueAt(i, boxFeatures + c);
      if(std::isfinite(score) && score > confidence) {
	confidence = score;
	classId = c;
      }
    }

    if(classId < 0 || confidence < cfg_.onnx_confidence_threshold) continue;

    // Standard YOLO output uses center-x, center-y, width, height
    // in network-input pixels.
    float cx = valueAt(i, 0);
    float cy = valueAt(i, 1);
    float width = valueAt(i, 2);
    float height = valueAt(i, 3);

    if(!std::isfinite(cx) || !std::isfinite(cy) ||
	!std::isfinite(width) || !std::isfinite(height) ||
	width <= 0.0f || height <= 0.0f) {
      continue;
    }

    // Accommodate normalized coordinates if an exporter emits them.
    if(std::max({std::abs(cx), std::abs(cy), std::abs(width), std::abs(height)}) <= 1.5f) {
      cx *= cfg_.onnx_input_width;
      width *= cfg_.onnx_input_width;
      cy *= cfg_.onnx_input_height;
      height *= cfg_.onnx_input_height;
    }

    const float x1 = cx - width * 0.5f;
    const float y1 = cy - height * 0.5f;
    const float x2 = cx + width * 0.5f;
    const float y2 = cy + height * 0.5f;

    // Undo letterbox padding and scaling to map back to region coordinates.
    const float leftF = (x1 - static_cast<float>(padLeft)) / scale;
    const float topF = (y1 - static_cast<float>(padTop)) / scale;
    const float rightF = (x2 - static_cast<float>(padLeft)) / scale;
    const float bottomF = (y2 - static_cast<float>(padTop)) / scale;

    const int left = std::clamp(static_cast<int>(std::floor(leftF)), 0, region.cols);
    const int top = std::clamp(static_cast<int>(std::floor(topF)), 0, region.rows);
    const int right = std::clamp(static_cast<int>(std::ceil(rightF)), 0, region.cols);
    const int bottom = std::clamp(static_cast<int>(std::ceil(bottomF)), 0, region.rows);

    if(right <= left || bottom <= top) continue;

    const int candidateIndex = static_cast<int>(candidates.size());
    candidates.push_back({
	cv::Rect(left, top, right - left, bottom - top),
	confidence,
	classId
      });
    candidatesByClass[classId].push_back(candidateIndex);
  }

  // Run OpenCV NMS independently for each class.
  for(const auto& classEntry : candidatesByClass) {
    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    boxes.reserve(classEntry.second.size());
    scores.reserve(classEntry.second.size());

    for(const int candidateIndex : classEntry.second) {
      boxes.push_back(candidates[candidateIndex].box);
      scores.push_back(candidates[candidateIndex].confidence);
    }

    std::vector<int> keptIndices;
    cv::dnn::NMSBoxes(boxes, scores,
		      cfg_.onnx_confidence_threshold,
		      cfg_.onnx_nms_threshold,
		      keptIndices);

    for(const int keptIndex : keptIndices) {
      Candidate candidate = candidates[classEntry.second[keptIndex]];
      ObjectDetection object;
      object.found = true;
      object.class_id = candidate.classId;
      object.confidence = candidate.confidence;
      object.area = areaName;
      object.box = cv::Rect(candidate.box.x + offsetX,
			    candidate.box.y + offsetY,
			    candidate.box.width,
			    candidate.box.height);
      
      detectedObjects.push_back(object);
      /*
      if(!best.found || candidate.confidence > best.confidence) {
	best.found = true;
	best.class_id = candidate.classId;
	best.confidence = candidate.confidence;
	best.area = areaName;
	best.box = cv::Rect(candidate.box.x + offsetX,
			    candidate.box.y + offsetY,
			    candidate.box.width,
			    candidate.box.height);
      }
      */
    }
  }

  return detectedObjects;
}

std::vector<ObjectDetection> Detector::detectObjects(const cv::Mat& frame) {
  std::vector<ObjectDetection> detectedObjects;
  if(frame.empty()) return detectedObjects;

  if(cfg_.areas.empty()) {
    return detectInRegion(frame, "full_frame", 0, 0);
  }

  for(const auto& area : cfg_.areas) {
    const cv::Rect roi(area.x, area.y, cfg_.area_width, cfg_.area_height);
    if(roi.x < 0 || roi.y < 0 || roi.x + roi.width > frame.cols ||
	roi.y + roi.height > frame.rows) {
      std::cerr << "Skipping [" << area.name << "]: rectangle "
		<< roi.width << "x" << roi.height << " at ("
		<< roi.x << "," << roi.y << ") exceeds frame "
		<< frame.cols << "x" << frame.rows << "\n";
      continue;
    }

    std::vector<ObjectDetection> areaObjects = detectInRegion(frame(roi), area.name, area.x, area.y);
    for(auto &areaObject: areaObjects) {
      detectedObjects.push_back(areaObject);
    }

    /*
    if(candidate.found &&
	(!best.found || candidate.confidence > best.confidence)) {
      best = candidate;
    }
    */
  }

  return detectedObjects;
}

void Detector::identifyBirdSpecies(const cv::Mat& frame, ObjectDetection& detection) {
  if(!cfg_.onnx_bird_species_enabled || !detection.found || detection.box.width <= 0 || detection.box.height <= 0) {
    return;
  }

  const float wanted = std::max(48.0f, std::max(detection.box.width, detection.box.height) * 1.25f);

  const int side = std::max(1, std::min(static_cast<int>(std::round(wanted)),
					std::min(frame.cols, frame.rows)));

  const int cx = detection.box.x + detection.box.width / 2;
  const int cy = detection.box.y + detection.box.height / 2;
  const int x = std::clamp(cx - side / 2, 0, frame.cols - side);
  const int y = std::clamp(cy - side / 2, 0, frame.rows - side);
  const cv::Mat square = frame(cv::Rect(x, y, side, side));

  cv::Mat resized, rgb;
  cv::resize(square, resized, cv::Size(birdInputSize_, birdInputSize_),
	     0, 0, cv::INTER_AREA);
  cv::cvtColor(resized, rgb, cv::COLOR_BGR2RGB);

  // Bird model input: float32 NHWC [1, size, size, 3], RGB in [0,255].
  const int dims[4] = {1, birdInputSize_, birdInputSize_, 3};
  cv::Mat input(4, dims, CV_32F);
  float* dst = input.ptr<float>();

  for(int row = 0; row < rgb.rows; ++row) {
    const cv::Vec3b* src = rgb.ptr<cv::Vec3b>(row);
    for(int col = 0; col < rgb.cols; ++col) {
      *dst++ = static_cast<float>(src[col][0]);
      *dst++ = static_cast<float>(src[col][1]);
      *dst++ = static_cast<float>(src[col][2]);
    }
  }

  birdNet_.setInput(input, birdInputName_);
  cv::Mat logits = birdNet_.forward(birdOutputName_);
  if(logits.empty()) {
    throw std::runtime_error("Bird classifier returned empty output");
  }

  cv::Mat flat = logits.reshape(1, 1);
  if(static_cast<size_t>(flat.total()) != birdLabels_.size()) {
    throw std::runtime_error(
			     "Bird classifier output count does not match metadata labels");
  }

  const float* values = flat.ptr<float>();
  const float maxLogit = *std::max_element(values, values + flat.total());

  std::vector<double> probabilities(flat.total());
  double sum = 0.0;
  for(size_t i = 0; i < probabilities.size(); ++i) {
    probabilities[i] = std::exp(static_cast<double>(values[i] - maxLogit));
    sum += probabilities[i];
  }
  if(sum <= 0.0) return;

  const size_t bestIndex = static_cast<size_t>(
					       std::distance(probabilities.begin(),
							     std::max_element(probabilities.begin(), probabilities.end())));

  const float confidence = static_cast<float>(probabilities[bestIndex] / sum);
  detection.speciesConfidence = confidence;
  detection.species =
    confidence >= cfg_.onnx_bird_species_confidence_threshold?birdLabels_[bestIndex]:"bird";
}
