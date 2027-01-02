#pragma once
#include "inireader.h"

#include <string>
#include <vector>

struct DetectionArea {
  std::string name;
  int x = 0;
  int y = 0;
  int w = 640;
  int h = 480;
};

class Config {
public:
  Config(const std::string& path);
  // RTSP stream related
  std::string rtsp_url;
  bool rtsp_use_tcp = true;
  int rtsp_reconnect_seconds = 5;
  int rtsp_timeout_seconds = 10;
  int rtsp_frame_skip = 15;

  // YOLO detection related
  std::string yolo_onnx_path = "/opt/rtspdetect/models/yolo26s.onnx";
  int yolo_input_width = 640;
  int yolo_input_height = 640;
  float yolo_confidence_threshold = 0.60;
  float yolo_nms_threshold = 0.45;
  bool bird_species_enabled = true;
  std::string bird_species_onnx_path = "/opt/rtspdetect/models/bird-species-eu-nw.onnx";
  std::string bird_species_metadata_path = "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json";
  float bird_species_confidence_threshold = 0.60;

  // motion-gated YOLO related
  bool motion_enabled = true;
  int motion_pixel_threshold = 10;
  float motion_min_changed_percent = 2.0;
  int motion_yolo_active_seconds = 10;

  // mqtt related
  bool mqtt_enabled = true;
  std::string mqtt_host = "127.0.0.1";
  int mqtt_port = 1883;
  std::string mqtt_username;
  std::string mqtt_password;
  std::string mqtt_client_id = "rtspdetect";
  std::string mqtt_base_topic = "rtspdetect";
  std::string mqtt_discovery_prefix = "homeassistant";
  std::string mqtt_device_id = "rtspdetect";
  std::string mqtt_device_name = "RTSP Stream ONNX Detector";
  bool mqtt_publish_initial_off = true;
  int mqtt_cooldown_seconds = 20;

  // export related
  bool export_enabled = false;
  std::string export_path = "exports";
  
  // motionareaN related
  std::vector<DetectionArea> motionAreas;
  // yoloareaN related
  std::vector<DetectionArea> yoloAreas;

  // Which objects to detect. Everything else will be ignored.
  std::vector<std::string> includeObjects;

private:
  DetectionArea parseAreaSection(const ConfigReader &config, const std::string &areaString);
};
