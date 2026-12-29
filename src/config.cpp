#include "config.h"
#include "inireader.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <map>

Config Config::load(const std::string& path) {
  Config cfg;
  ConfigReader config(path);

  // rtsp section
  cfg.rtsp_url = config.get<std::string>("rtsp", "url", "localhost");
  cfg.rtsp_use_tcp = config.get<bool>("rtsp", "use_tcp", true);
  cfg.rtsp_frame_skip = config.get<int>("rtsp", "frame_skip", 10);
  cfg.rtsp_timeout_seconds = config.get<int>("rtsp", "timeout_seconds", 10);
  cfg.rtsp_reconnect_seconds = config.get<int>("rtsp", "reconnect_seconds", 10);

  // detection section
  cfg.detection_cooldown_seconds = config.get<int>("detection", "cooldown_seconds", 10);
  cfg.yolo_onnx_path = config.get<std::string>("detection", "yolo_onnx_path", "/opt/rtspdetect/models/yolo26s.onnx");
  cfg.yolo_input_width = config.get<int>("detection", "yolo_input_width", 640);
  cfg.yolo_input_height = config.get<int>("detection", "yolo_input_height", 640);
  cfg.yolo_confidence_threshold = config.get<double>("detection", "yolo_confidence_threshold", 0.35f);
  cfg.yolo_nms_threshold = config.get<double>("detection", "yolo_nms_threshold", 0.45f);
  cfg.bird_species_enabled = config.get<bool>("detection", "bird_species_enabled", true);
  cfg.bird_species_onnx_path = config.get<std::string>("detection", "bird_species_onnx_path", "/opt/rtspdetect/models/bird-species-eu-nw.onnx");
  cfg.bird_species_metadata_path = config.get<std::string>("detection", "bird_species_metadata_path", "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json");
  cfg.bird_species_confidence_threshold = config.get<double>("detection", "bird_species_confidence_threshold", 0.80f);

  // motion section
  cfg.motion_enabled = config.get<bool>("motion", "enabled", true);
  cfg.motion_pixel_threshold = config.get<int>("motion", "pixel_threshold", 25);
  cfg.motion_min_changed_percent = config.get<double>("motion", "min_changed_percent", 0.15f);
  cfg.motion_yolo_active_seconds = config.get<int>("motion", "yolo_active_seconds", 30);

  // mqtt section
  cfg.mqtt_enabled = config.get<bool>("mqtt", "enabled", true);
  cfg.mqtt_host = config.get<std::string>("mqtt", "host", "localhost");
  cfg.mqtt_port = config.get<int>("mqtt", "port", 1883);
  cfg.mqtt_username = config.get<std::string>("mqtt", "username", "");
  cfg.mqtt_password = config.get<std::string>("mqtt", "password", "");
  cfg.mqtt_client_id = config.get<std::string>("mqtt", "client_id", "rtspdetect");
  cfg.mqtt_base_topic = config.get<std::string>("mqtt", "base_topic", "rtspdetect");
  cfg.mqtt_discovery_prefix = config.get<std::string>("mqtt", "discovery_prefix", "homeassistant");
  cfg.mqtt_device_id = config.get<std::string>("mqtt", "device_id", "rtspdetect");
  cfg.mqtt_device_name = config.get<std::string>("mqtt", "device_name", "RTSP Stream ONNX Detector");
  cfg.mqtt_publish_initial_off = config.get<bool>("mqtt", "publish_initial_off", true);

  // areaN
  const std::string areaBaseName = "area";
  int areaIdx = 1;
  while (config.hasSection(areaBaseName + std::to_string(areaIdx))) {
    DetectionArea newArea;
    newArea.name = areaBaseName + std::to_string(areaIdx);
    newArea.x = config.get<int>(areaBaseName + std::to_string(areaIdx), "x", 0);
    newArea.y = config.get<int>(areaBaseName + std::to_string(areaIdx), "y", 0);
    newArea.w = config.get<int>(areaBaseName + std::to_string(areaIdx), "w", 640);
    newArea.h = config.get<int>(areaBaseName + std::to_string(areaIdx), "h", 480);
    cfg.areas.push_back(newArea);
    areaIdx++;
  }

  if (cfg.motion_pixel_threshold < 0 ||
      cfg.motion_min_changed_percent < 0.0f ||
      cfg.motion_yolo_active_seconds < 1) {
    throw std::runtime_error("Invalid motion settings in [motion]");
  }

  return cfg;
}
