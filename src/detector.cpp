#include "detector.hpp"
#include <opencv2/imgproc.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

Detector::Detector(const Config& cfg) : cfg_(cfg) {
    net_ = cv::dnn::readNetFromONNX(cfg.model_path);
    if(net_.empty()) throw std::runtime_error("Could not load YOLO ONNX model: " + cfg.model_path);
    net_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
    net_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);

    cv::setNumThreads(2);

    if(cfg_.bird_species_enabled) {
        if(!std::ifstream(cfg_.bird_species_model_path))
            throw std::runtime_error("Bird species model not found. Run scripts/download-bird-model.sh or set bird_species_enabled=false. Expected: " + cfg_.bird_species_model_path);
        if(!std::ifstream(cfg_.bird_species_metadata_path))
            throw std::runtime_error("Bird species metadata not found: " + cfg_.bird_species_metadata_path);
        birdNet_ = cv::dnn::readNetFromONNX(cfg_.bird_species_model_path);
        if(birdNet_.empty()) throw std::runtime_error("Could not load bird species ONNX model: " + cfg_.bird_species_model_path);
        birdNet_.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
        birdNet_.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
        loadBirdMetadata();
	printf("Bird species classifier loaded (%lu labels)\n", birdLabels_.size());
    }
}

void Detector::loadBirdMetadata() {
    // OpenCV FileStorage can read JSON, including the nested labels array.
    cv::FileStorage fs(cfg_.bird_species_metadata_path, cv::FileStorage::READ | cv::FileStorage::FORMAT_JSON);
    if(!fs.isOpened()) throw std::runtime_error("Cannot read bird metadata JSON: " + cfg_.bird_species_metadata_path);
    cv::FileNode input=fs["input"];
    if(!input.empty()) {
        if(!input["size"].empty()) input["size"] >> birdInputSize_;
        if(!input["name"].empty()) input["name"] >> birdInputName_;
    }
    cv::FileNode output=fs["output"];
    if(!output.empty() && !output["name"].empty()) output["name"] >> birdOutputName_;
    cv::FileNode labels=fs["labels"];
    if(labels.empty() || !labels.isSeq()) throw std::runtime_error("Bird metadata has no labels array");
    for(auto it=labels.begin(); it!=labels.end(); ++it) {
        std::vector<std::string> names;
        (*it) >> names;
        if(names.size() >= 2) birdLabels_.push_back(names[1]); // English name.
        else if(!names.empty()) birdLabels_.push_back(names[0]);
        else birdLabels_.push_back("unknown");
    }
    if(birdInputSize_<=0 || birdLabels_.empty())
        throw std::runtime_error("Bird metadata is missing input size or labels");
}

bool Detector::isAnimalClass(int id) const { return id >= 14 && id <= 23; }

std::string Detector::className(int id) const {
    static const char* names[] = {"bird","cat","dog","horse","sheep","cow","elephant","bear","zebra","giraffe"};
    return isAnimalClass(id) ? names[id - 14] : "";
}

AnimalDetection Detector::detectInRegion(const cv::Mat& region, const std::string& areaName,
                                          int offsetX, int offsetY) {
    AnimalDetection best;
    if(region.empty()) return best;

    cv::Mat blob = cv::dnn::blobFromImage(region, 1.0/255.0,
        cv::Size(cfg_.input_width,cfg_.input_height), cv::Scalar(), true, false);
    net_.setInput(blob);
    std::vector<cv::Mat> outputs;
    net_.forward(outputs, net_.getUnconnectedOutLayersNames());
    if(outputs.empty()) return best;

    cv::Mat out=outputs[0];
    if(out.dims != 3) {
        std::cerr << "Unsupported YOLO ONNX output dimensions; expected [1,84,N] or [1,N,84].\\n";
        return best;
    }
    int a=out.size[1], b=out.size[2];
    bool channelsFirst = (a <= 256 && b > a);
    int features = channelsFirst ? a : b;
    int count = channelsFirst ? b : a;
    if(features < 24) return best;

    cv::Mat data(features,count,CV_32F, out.ptr<float>());
    if(!channelsFirst) {
        cv::Mat transposed;
        cv::transpose(data,transposed);
        data=transposed;
    }

    for(int i=0;i<count;++i) {
        float score=0.0f;
        int classId=-1;
        for(int cls=14; cls<=23 && (4+cls)<features; ++cls) {
            const float candidate=data.at<float>(4+cls,i);
            if(candidate>score) { score=candidate; classId=cls; }
        }
        if(classId>=0 && isAnimalClass(classId) && score>=cfg_.confidence_threshold &&
           (!best.found || score>best.confidence)) {
            const float cx=data.at<float>(0,i), cy=data.at<float>(1,i);
            const float bw=data.at<float>(2,i), bh=data.at<float>(3,i);
            const float sx=static_cast<float>(region.cols)/cfg_.input_width;
            const float sy=static_cast<float>(region.rows)/cfg_.input_height;
            int left=std::max(0, static_cast<int>(std::floor((cx-bw/2.0f)*sx)));
            int top=std::max(0, static_cast<int>(std::floor((cy-bh/2.0f)*sy)));
            int right=std::min(region.cols, static_cast<int>(std::ceil((cx+bw/2.0f)*sx)));
            int bottom=std::min(region.rows, static_cast<int>(std::ceil((cy+bh/2.0f)*sy)));
            if(right<=left || bottom<=top) continue;
            best.found=true;
            best.animal=className(classId);
            best.confidence=score;
            best.area=areaName;
            best.box=cv::Rect(left+offsetX, top+offsetY, right-left, bottom-top);
        }
    }
    return best;
}

AnimalDetection Detector::detectAnimal(const cv::Mat& frame) {
    AnimalDetection best;
    if(frame.empty()) return best;

    if(cfg_.areas.empty())
        return detectInRegion(frame, "full_frame", 0, 0);

    for(const auto& area : cfg_.areas) {
        const cv::Rect roi(area.x, area.y, cfg_.area_width, cfg_.area_height);
        if(roi.x + roi.width > frame.cols || roi.y + roi.height > frame.rows) {
            std::cerr << "Skipping [" << area.name << "]: rectangle "
                      << roi.width << "x" << roi.height << " at ("
                      << roi.x << "," << roi.y << ") exceeds frame "
                      << frame.cols << "x" << frame.rows << "\\n";
            continue;
        }
        AnimalDetection candidate=detectInRegion(frame(roi), area.name, area.x, area.y);
        if(candidate.found && (!best.found || candidate.confidence>best.confidence))
            best=candidate;
    }
    return best;
}

void Detector::identifyBirdSpecies(const cv::Mat& frame, AnimalDetection& detection) {
    if(!cfg_.bird_species_enabled || !detection.found || detection.animal!="bird" ||
       detection.box.width<=0 || detection.box.height<=0) return;

    // Pajaritos expects a square crop: 1.25 x the longer YOLO box edge, min 48 px.
    const float wanted=std::max(48.0f, std::max(detection.box.width,detection.box.height)*1.25f);
    const int side=std::max(1, std::min(static_cast<int>(std::round(wanted)),
                                        std::min(frame.cols,frame.rows)));
    const int cx=detection.box.x+detection.box.width/2;
    const int cy=detection.box.y+detection.box.height/2;
    const int x=std::clamp(cx-side/2, 0, frame.cols-side);
    const int y=std::clamp(cy-side/2, 0, frame.rows-side);
    cv::Mat square=frame(cv::Rect(x,y,side,side));

    cv::Mat resized, rgb;
    cv::resize(square,resized,cv::Size(birdInputSize_,birdInputSize_),0,0,cv::INTER_AREA);
    cv::cvtColor(resized,rgb,cv::COLOR_BGR2RGB);

    // Model input is float32 NHWC [1,320,320,3], RGB values in [0,255].
    const int dims[4]={1,birdInputSize_,birdInputSize_,3};
    cv::Mat input(4,dims,CV_32F);
    float* dst=input.ptr<float>();
    for(int row=0; row<rgb.rows; ++row) {
        const cv::Vec3b* src=rgb.ptr<cv::Vec3b>(row);
        for(int col=0; col<rgb.cols; ++col) {
            *dst++=static_cast<float>(src[col][0]);
            *dst++=static_cast<float>(src[col][1]);
            *dst++=static_cast<float>(src[col][2]);
        }
    }

    birdNet_.setInput(input,birdInputName_);
    cv::Mat logits=birdNet_.forward(birdOutputName_);
    if(logits.empty()) throw std::runtime_error("Bird classifier returned empty output");
    cv::Mat flat=logits.reshape(1,1);
    if(static_cast<size_t>(flat.total())!=birdLabels_.size())
        throw std::runtime_error("Bird classifier output count does not match metadata labels");

    const float* values=flat.ptr<float>();
    float maxLogit=*std::max_element(values,values+flat.total());
    std::vector<double> probs(flat.total());
    double sum=0.0;
    for(size_t i=0;i<probs.size();++i) {
        probs[i]=std::exp(static_cast<double>(values[i]-maxLogit));
        sum+=probs[i];
    }
    if(sum<=0.0) return;
    const size_t best=static_cast<size_t>(std::distance(probs.begin(),std::max_element(probs.begin(),probs.end())));
    const float confidence=static_cast<float>(probs[best]/sum);
    detection.speciesConfidence=confidence;
    detection.species=(confidence>=cfg_.bird_species_confidence_threshold) ? birdLabels_[best] : "bird";
}
