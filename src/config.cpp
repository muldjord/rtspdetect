#include "config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <map>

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
Config Config::load(const std::string& path) {
  std::ifstream f(path);
  if(!f) throw std::runtime_error("Cannot open config file: " + path);
  std::unordered_map<std::string,std::string> kv;
  std::map<std::string, std::map<std::string,std::string>> sections;
  std::string section, line;
  while (std::getline(f,line)) {
    line=trim(line);
    if(line.empty() || line[0]=='#' || line[0]==';') continue;
    if(line.front()=='[' && line.back()==']') {
      section=trim(line.substr(1,line.size()-2));
      continue;
    }
    auto p=line.find('=');
    if(p!=std::string::npos) {
      std::string key=trim(line.substr(0,p));
      std::string value=trim(line.substr(p+1));
      kv[key]=value; // retain compatibility with existing flat-key lookups
      if(!section.empty()) sections[section][key]=value;
    }
  }
  Config c;
  auto get = [&](const std::string& k,const std::string& d){ auto i=kv.find(k); return i==kv.end()?d:i->second; };
  c.rtsp_url=get("rtsp_url","");
  c.rtsp_frame_skip=std::max(1,std::stoi(get("rtsp_frame_skip",std::to_string(c.rtsp_frame_skip))));
  c.rtsp_reconnect_seconds=std::max(1,std::stoi(get("rtsp_reconnect_seconds",std::to_string(c.rtsp_reconnect_seconds))));
  c.rtsp_use_tcp=boolean(get("rtsp_transport_tcp","true"));
  c.rtsp_timeout_seconds=std::stoi(get("rtsp_timeout_seconds","10"));

  c.onnx_model_path=get("onnx_model_path",c.onnx_model_path);
  c.onnx_input_width=std::stoi(get("onnx_input_width",std::to_string(c.onnx_input_width)));
  c.onnx_input_height=std::stoi(get("onnx_input_height",std::to_string(c.onnx_input_height)));
  c.onnx_bird_species_enabled=boolean(get("onnx_bird_species_enabled",c.onnx_bird_species_enabled?"true":"false"));
  c.onnx_bird_species_model_path=get("onnx_bird_species_model_path",c.onnx_bird_species_model_path);
  c.onnx_bird_species_metadata_path=get("onnx_bird_species_metadata_path",c.onnx_bird_species_metadata_path);
  c.onnx_bird_species_confidence_threshold=std::stof(get("onnx_bird_species_confidence_threshold",std::to_string(c.onnx_bird_species_confidence_threshold)));
  c.onnx_confidence_threshold=std::stof(get("onnx_confidence_threshold",std::to_string(c.onnx_confidence_threshold)));
  c.onnx_nms_threshold=std::stof(get("onnx_nms_threshold",std::to_string(c.onnx_nms_threshold)));

  c.mqtt_enabled=boolean(get("mqtt_enabled",c.mqtt_enabled?"true":"false"));
  c.mqtt_host=get("mqtt_host",c.mqtt_host);
  c.mqtt_port=std::stoi(get("mqtt_port",std::to_string(c.mqtt_port)));
  c.mqtt_username=get("mqtt_username","");
  c.mqtt_password=get("mqtt_password","");
  c.mqtt_client_id=get("mqtt_client_id",c.mqtt_client_id);
  c.mqtt_discovery_prefix=get("mqtt_discovery_prefix",c.mqtt_discovery_prefix);
  c.mqtt_device_id=get("mqtt_device_id",c.mqtt_device_id);
  c.mqtt_device_name=get("mqtt_device_name",c.mqtt_device_name);
  c.mqtt_base_topic=get("mqtt_base_topic",c.mqtt_base_topic);
  c.mqtt_publish_initial_off=boolean(get("mqtt_publish_initial_off","true"));

  c.detection_cooldown_seconds=std::stoi(get("detection_cooldown_seconds",std::to_string(c.detection_cooldown_seconds)));

  c.area_width=std::stoi(get("area_width",std::to_string(c.area_width)));
  c.area_height=std::stoi(get("area_height",std::to_string(c.area_height)));
  for(const auto& entry : sections) {
    const std::string& name=entry.first;
    if(name=="areas" || name.rfind("area",0)!=0) continue;
    auto xi=entry.second.find("x"), yi=entry.second.find("y");
    if(xi==entry.second.end() || yi==entry.second.end())
      throw std::runtime_error("Each [areaN] section must define both x and y");
    DetectionArea a;
    a.name=name;
    a.x=std::stoi(xi->second);
    a.y=std::stoi(yi->second);
    if(a.x<0 || a.y<0) throw std::runtime_error("Area x/y coordinates cannot be negative: ["+name+"]");
    c.areas.push_back(a);
  }
  std::sort(c.areas.begin(),c.areas.end(),[](const DetectionArea& a,const DetectionArea& b){return a.name<b.name;});
  if(c.onnx_input_width<=0 || c.onnx_input_height<=0) throw std::runtime_error("input dimensions must be positive");
  if(c.rtsp_url.empty()) throw std::runtime_error("rtsp_url must be set in the INI file");
  if(c.detection_cooldown_seconds<0) throw std::runtime_error("cooldown_seconds cannot be negative");
  if(c.area_width<=0 || c.area_height<=0) throw std::runtime_error("area dimensions must be positive");
  if(c.onnx_bird_species_confidence_threshold<0.0f || c.onnx_bird_species_confidence_threshold>1.0f)
    throw std::runtime_error("bird_species_confidence_threshold must be between 0 and 1");
  return c;
}
