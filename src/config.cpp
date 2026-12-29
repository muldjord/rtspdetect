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

/*
static std::string trim(std::string s) {
  auto ws=[](unsigned char c){ return std::isspace(c); };
  s.erase(s.begin(), std::find_if_not(s.begin(), s.end(), ws));
  s.erase(std::find_if_not(s.rbegin(), s.rend(), ws).base(), s.end());
  return s;
}
static bool boolean(const std::string& s) {
  std::string v=s; std::transform(v.begin(),v.end(),v.begin(),[](unsigned char c){return std::tolower(c);});
  return v=="true" || v=="yes" || v=="1" || v=="on";
}
*/

bool parseBool(std::string val, bool fallback = false) {
  if (val.empty()) return fallback;

  // Convert to lowercase so "TRUE", "True", and "true" all work
  std::transform(val.begin(), val.end(), val.begin(),
		 [](unsigned char c) { return std::tolower(c); });

  if (val == "true" || val == "1" || val == "yes") return true;
  if (val == "false" || val == "0" || val == "no") return false;
    
  return fallback;
}

Config Config::load(const std::string& path) {
  Config cfg;
  ConfigReader config(path);

  // rtsp section
  cfg.rtsp_url = config.get<std::string>("rtsp", "url", "localhost");
  cfg.rtsp_use_tcp = config.get<bool>("rtsp", "use_tcp", true);
  cfg.rtsp_frame_skip = config.get<int>("rtsp", "frame_skip", 10);
  cfg.rtsp_timeout_seconds = config.get<int>("rtsp", "timeout_seconds", 10);
  cfg.rtsp_reconnect_seconds= config.get<int>("rtsp", "reconnect_seconds", 10);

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
  std::string areaBaseName = "area";
  int areaIdx = 1;
  while(config.hasSection(areaBaseName + std::to_string(areaIdx))) {
    DetectionArea newArea;
    newArea.name = areaBaseName + std::to_string(areaIdx);
    newArea.x = config.get<int>(areaBaseName + std::to_string(areaIdx), "x", 0);
    newArea.y = config.get<int>(areaBaseName + std::to_string(areaIdx), "y", 0);
    newArea.w = config.get<int>(areaBaseName + std::to_string(areaIdx), "w", 640);
    newArea.h = config.get<int>(areaBaseName + std::to_string(areaIdx), "h", 480);
    cfg.areas.push_back(newArea);
    areaIdx++;
  }

  /*
  if(cfg.onnx_input_width<=0 || cfg.onnx_input_height<=0) throw std::runtime_error("input dimensions must be positive");
  if(cfg.rtsp_url.empty()) throw std::runtime_error("rtsp_url must be set in the INI file");
  if(cfg.detection_cooldown_seconds<0) throw std::runtime_error("cooldown_seconds cannot be negative");
  if(cfg.area_width<=0 || cfg.area_height<=0) throw std::runtime_error("area dimensions must be positive");
  if(cfg.onnx_bird_species_confidence_threshold<0.0f || cfg.onnx_bird_species_confidence_threshold>1.0f)
    throw std::runtime_error("bird_species_confidence_threshold must be between 0 and 1");
  */
  return cfg;
}
