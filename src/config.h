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
    std::string model_path = "/opt/raspi-animal-detect/models/yolov8n.onnx";
    bool bird_species_enabled = true;
    std::string bird_species_model_path = "/opt/raspi-animal-detect/models/bird-species-eu-nw.onnx";
    std::string bird_species_metadata_path = "/opt/raspi-animal-detect/models/bird-species-eu-nw-metadata.json";
    float bird_species_confidence_threshold = 0.80f;
    std::string mqtt_host = "127.0.0.1";
    int mqtt_port = 1883;
    std::string mqtt_username;
    std::string mqtt_password;
    std::string mqtt_client_id = "raspi_animal_detect";
    std::string discovery_prefix = "homeassistant";
    std::string device_id = "raspi_animal_detect";
    std::string device_name = "Raspberry Pi Animal Detector";
    std::string base_topic = "animal_detector";
    int cooldown_seconds = 30;
    int frame_skip = 2;
    int reconnect_seconds = 5;
    int input_width = 640;
    int input_height = 640;
    int area_width = 640;
    int area_height = 480;
    std::vector<DetectionArea> areas;
    float confidence_threshold = 0.35f;
    float nms_threshold = 0.45f;
    int animal_class_ids[10] = {14,15,16,17,18,19,20,21,22,23};
    bool publish_initial_off = true;
    bool use_tcp = true;
    int rtsp_timeout_seconds = 10;
    static Config load(const std::string& path);
};
