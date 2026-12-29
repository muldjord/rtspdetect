#pragma once
#include <string>
#include <vector>

struct DetectionArea {
  std::string name;
  int x = 0;
  int y = 0;
};

struct Config {
  // rtsp related
  std::string rtsp_url;
  bool rtsp_use_tcp = true;
  int rtsp_reconnect_seconds = 5;
  int rtsp_timeout_seconds = 10;
  int rtsp_frame_skip = 2;

  // detection related
  int detection_cooldown_seconds = 30;
  std::string yolo_onnx_path = "/opt/rtspdetect/models/yolo26s.onnx";
  int yolo_input_width = 640;
  int yolo_input_height = 640;
  float yolo_confidence_threshold = 0.35f;
  float yolo_nms_threshold = 0.45f;
  bool bird_species_enabled = true;
  std::string bird_species_onnx_path = "/opt/rtspdetect/models/bird-species-eu-nw.onnx";
  std::string bird_species_metadata_path = "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json";
  float bird_species_confidence_threshold = 0.80f;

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

  // areas related
  int areas_width = 640;
  int areas_height = 480;

  // areaN related
  std::vector<DetectionArea> areas;

  static Config load(const std::string& path);
};
