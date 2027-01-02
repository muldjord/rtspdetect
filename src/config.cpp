#include "config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <map>

Config::Config(const std::string& path) {
  ConfigReader config(path);

  // rtsp section
  rtsp_url = config.get<std::string>("rtsp", "url", "localhost");
  rtsp_use_tcp = config.get<bool>("rtsp", "use_tcp", true);
  rtsp_frame_skip = config.get<int>("rtsp", "frame_skip", 15);
  rtsp_timeout_seconds = config.get<int>("rtsp", "timeout_seconds", 10);
  rtsp_reconnect_seconds = config.get<int>("rtsp", "reconnect_seconds", 5);

  // detection section
  yolo_onnx_path = config.get<std::string>("detection", "yolo_onnx_path", "/opt/rtspdetect/models/yolo26s.onnx");
  yolo_input_width = config.get<int>("detection", "yolo_input_width", 640);
  yolo_input_height = config.get<int>("detection", "yolo_input_height", 640);
  yolo_confidence_threshold = config.get<double>("detection", "yolo_confidence_threshold", 0.60);
  yolo_nms_threshold = config.get<double>("detection", "yolo_nms_threshold", 0.45);
  bird_species_enabled = config.get<bool>("detection", "bird_species_enabled", true);
  bird_species_onnx_path = config.get<std::string>("detection", "bird_species_onnx_path", "/opt/rtspdetect/models/bird-species-eu-nw.onnx");
  bird_species_metadata_path = config.get<std::string>("detection", "bird_species_metadata_path", "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json");
  bird_species_confidence_threshold = config.get<double>("detection", "bird_species_confidence_threshold", 0.60);

  // motion section
  motion_enabled = config.get<bool>("motion", "enabled", true);
  motion_pixel_threshold = config.get<int>("motion", "pixel_threshold", 10);
  motion_min_changed_percent = config.get<double>("motion", "min_changed_percent", 2.0);
  motion_yolo_active_seconds = config.get<int>("motion", "yolo_active_seconds", 30);

  // mqtt section
  mqtt_enabled = config.get<bool>("mqtt", "enabled", true);
  mqtt_host = config.get<std::string>("mqtt", "host", "localhost");
  mqtt_port = config.get<int>("mqtt", "port", 1883);
  mqtt_username = config.get<std::string>("mqtt", "username", "");
  mqtt_password = config.get<std::string>("mqtt", "password", "");
  mqtt_client_id = config.get<std::string>("mqtt", "client_id", "rtspdetect");
  mqtt_base_topic = config.get<std::string>("mqtt", "base_topic", "rtspdetect");
  mqtt_discovery_prefix = config.get<std::string>("mqtt", "discovery_prefix", "homeassistant");
  mqtt_device_id = config.get<std::string>("mqtt", "device_id", "rtspdetect");
  mqtt_device_name = config.get<std::string>("mqtt", "device_name", "RTSP Stream ONNX Detector");
  mqtt_publish_initial_off = config.get<bool>("mqtt", "publish_initial_off", true);
  mqtt_cooldown_seconds = config.get<int>("mqtt", "cooldown_seconds", 20);

  // Export section
  export_enabled = config.get<bool>("export", "enabled", false);
  export_path = config.get<std::string>("export", "path", "exports");

  // Parse which objects to include
  std::string yolo_include_objects = config.get<std::string>("detection", "yolo_include_objects", "");
  if(yolo_include_objects != "") {
    std::stringstream ss(yolo_include_objects);
    std::string object;
  
    while(std::getline(ss, object, ',')) {
      includeObjects.push_back(object);
      printf("Detection enabled for: '%s'\n", object.c_str());
    }
  } else {
      printf("Detection enabled for all objects\n");
  }

  // motionarea1...2...N
  const std::string motionAreaBaseName = "motionarea";
  int motionAreaIdx = 1;
  while(config.hasSection(motionAreaBaseName + std::to_string(motionAreaIdx))) {
    motionAreas.push_back(parseAreaSection(config, motionAreaBaseName + std::to_string(motionAreaIdx)));
    motionAreaIdx++;
  }

  // yoloarea1...2...N
  const std::string yoloAreaBaseName = "yoloarea";
  int yoloAreaIdx = 1;
  while(config.hasSection(yoloAreaBaseName + std::to_string(yoloAreaIdx))) {
    yoloAreas.push_back(parseAreaSection(config, yoloAreaBaseName + std::to_string(yoloAreaIdx)));
    yoloAreaIdx++;
  }

  if(motion_pixel_threshold < 0 ||
     motion_min_changed_percent < 0.0f ||
     motion_yolo_active_seconds < 1) {
    throw std::runtime_error("Invalid motion settings in [motion]");
  }
}

DetectionArea Config::parseAreaSection(const ConfigReader &config, const std::string &areaString)
{
  DetectionArea area;

  area.name = areaString;
  area.x = config.get<int>(areaString, "x", 0);
  area.y = config.get<int>(areaString, "y", 0);
  area.w = config.get<int>(areaString, "w", 640);
  area.h = config.get<int>(areaString, "h", 480);

  return area;
}
