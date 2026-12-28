#pragma once
#include <string>
#include <vector>

struct DetectionArea {
  std::string name;
  int x = 0;
  int y = 0;
};

struct Config {
  std::string rtsp_url;
  bool rtsp_use_tcp = true;
  int rtsp_reconnect_seconds = 5;
  int rtsp_timeout_seconds = 10;
  int rtsp_frame_skip = 2;

  std::string onnx_model_path = "/opt/rtspdetect/models/yolo26s.onnx";
  float onnx_confidence_threshold = 0.35f;

  // We're doing NMS purging (removing overlapping detection boxes)
  float onnx_nms_threshold = 0.45f;

  bool onnx_bird_species_enabled = true;
  std::string onnx_bird_species_model_path = "/opt/rtspdetect/models/bird-species-eu-nw.onnx";
  std::string onnx_bird_species_metadata_path = "/opt/rtspdetect/models/bird-species-eu-nw-metadata.json";
  float onnx_bird_species_confidence_threshold = 0.80f;
  int onnx_input_width = 640;
  int onnx_input_height = 640;

  int detection_cooldown_seconds = 30;

  bool mqtt_enabled = true;
  std::string mqtt_host = "127.0.0.1";
  int mqtt_port = 1883;
  std::string mqtt_username;
  std::string mqtt_password;
  std::string mqtt_client_id = "rtspdetect";
  std::string mqtt_discovery_prefix = "homeassistant";
  std::string mqtt_device_id = "rtspdetect";
  std::string mqtt_device_name = "RTSP Stream ONNX Detector";
  std::string mqtt_base_topic = "rtspdetect";
  bool mqtt_publish_initial_off = true;


  int area_width = 640;
  int area_height = 480;
  std::vector<DetectionArea> areas;

  static Config load(const std::string& path);
};
