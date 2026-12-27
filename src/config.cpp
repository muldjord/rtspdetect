#include "config.hpp"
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
    if (!f) throw std::runtime_error("Cannot open config file: " + path);
    std::unordered_map<std::string,std::string> kv;
    std::map<std::string, std::map<std::string,std::string>> sections;
    std::string section, line;
    while (std::getline(f,line)) {
        line=trim(line);
        if (line.empty() || line[0]=='#' || line[0]==';') continue;
        if (line.front()=='[' && line.back()==']') {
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
    auto get=[&](const std::string& k,const std::string& d){ auto i=kv.find(k); return i==kv.end()?d:i->second; };
    c.rtsp_url=get("rtsp_url","");
    c.model_path=get("model_path",c.model_path);
    c.bird_species_enabled=boolean(get("bird_species_enabled",c.bird_species_enabled?"true":"false"));
    c.bird_species_model_path=get("bird_species_model_path",c.bird_species_model_path);
    c.bird_species_metadata_path=get("bird_species_metadata_path",c.bird_species_metadata_path);
    c.bird_species_confidence_threshold=std::stof(get("bird_species_confidence_threshold",std::to_string(c.bird_species_confidence_threshold)));
    c.mqtt_host=get("mqtt_host",c.mqtt_host);
    c.mqtt_port=std::stoi(get("mqtt_port",std::to_string(c.mqtt_port)));
    c.mqtt_username=get("mqtt_username","");
    c.mqtt_password=get("mqtt_password","");
    c.mqtt_client_id=get("mqtt_client_id",c.mqtt_client_id);
    c.discovery_prefix=get("discovery_prefix",c.discovery_prefix);
    c.device_id=get("device_id",c.device_id);
    c.device_name=get("device_name",c.device_name);
    c.base_topic=get("base_topic",c.base_topic);
    c.cooldown_seconds=std::stoi(get("cooldown_seconds",std::to_string(c.cooldown_seconds)));
    c.frame_skip=std::max(1,std::stoi(get("frame_skip",std::to_string(c.frame_skip))));
    c.reconnect_seconds=std::max(1,std::stoi(get("reconnect_seconds",std::to_string(c.reconnect_seconds))));
    c.input_width=std::stoi(get("input_width",std::to_string(c.input_width)));
    c.input_height=std::stoi(get("input_height",std::to_string(c.input_height)));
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
    c.confidence_threshold=std::stof(get("confidence_threshold",std::to_string(c.confidence_threshold)));
    c.nms_threshold=std::stof(get("nms_threshold",std::to_string(c.nms_threshold)));
    c.publish_initial_off=boolean(get("publish_initial_off","true"));
    c.use_tcp=boolean(get("rtsp_transport_tcp","true"));
    c.rtsp_timeout_seconds=std::stoi(get("rtsp_timeout_seconds","10"));
    if(c.rtsp_url.empty()) throw std::runtime_error("rtsp_url must be set in the INI file");
    if(c.cooldown_seconds<0) throw std::runtime_error("cooldown_seconds cannot be negative");
    if(c.input_width<=0 || c.input_height<=0) throw std::runtime_error("input dimensions must be positive");
    if(c.area_width<=0 || c.area_height<=0) throw std::runtime_error("area dimensions must be positive");
    if(c.bird_species_confidence_threshold<0.0f || c.bird_species_confidence_threshold>1.0f)
        throw std::runtime_error("bird_species_confidence_threshold must be between 0 and 1");
    return c;
}
