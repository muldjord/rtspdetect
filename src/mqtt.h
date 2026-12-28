#pragma once
#include "config.h"
#include "detector.h"

#include <mosquitto.h>
#include <string>

class Mqtt {
public:
  explicit Mqtt(const Config& cfg);
  ~Mqtt();
  bool connect();
  void publishDetectedObjects(const std::vector<ObjectDetection> &detectedObjects);
private:
  const Config& cfg_;
  mosquitto* client_ = nullptr;
  std::string eventTopic() const;
  std::string detailsTopic() const;
  void publishDiscovery();
};
