# RTSP Stream ONNX Detector
This software connects to an RTSP video stream and runs continuous animal detection on the specified areas of the video stream using ONNX model inference. When an animal is detected it will send an MQTT message to the configured broker for further processing.

It will detect all of the yolo26 model objects. If it detects a bird it will process the specific area further using the `bird-species-eu-nw` model which can detect most bird species in the North-European areas.

All inference is done on the CPU of the machine running it. It is not recommended to run it on a Raspberry Pi where the RTSP stream is also running. It might work but it will be excrutiatingly slow at the inference stage and the RTSP stream will probably spit out errors due to not having enough CPU headroom for the streaming (even if it runs on a separate thread). But you can try, of course.

Instead I recommend running it on a separate machine with a good multi-core x86 CPU to make sure inference is fast.

NOTE! This project was, to a large degree, AI coded. I want to be transparent about this. I have been cleaning up and expanding the code by hand, but the initial core parts of the software was prompted.

All documentation was handwritten though. Which... I guess, might be a bad thing, haha!

## Getting up and running

### config.ini
Start by creating a `config.ini` by copying the example `config.ini.example`. Edit all relevant information. Some information is the stuff we configure further down so come back to this file when you are ready.

Description of all available config variables can be found [here](docs/CONFIG.md)

### Set up MQTT
This software is meant to be used with Home Assistant. More specifically it can send MQTT messages to the Mosquitto broker in Home Assistant. Of course this doesn't mean you *have* to use Home Assistant, but that is what it was designed for.

If you already have the Mosquitto broker installed in your Home Assistant instance you just need to set up a user we can use to communicate as a device to Home Assistant.

* Open up Home Assistant in a browser with an admin user
* Go to Settings->People->Users
* Add new user `rtspdetect`
 * Display name: `RTSP stream ONNX Detector MQTT user`
 * Username: `rtspdetect`
 * Password: A secure but NON-ESSENTIAL password (Meaning: Don't use a password you use for important stuff elsewhere)
 * Set `Local access only` to `ON`
 * Leave Administrator at `OFF`

Use these credentials in `config.ini` as mentioned below.

When the software is running you should now see a `RTSP Stream ONNX Detector` device under Settings->Devices & services->MQTT with a trigger you can use in automations.

#### How to use the MQTT messages in Home Assistant
An example could be to send a message to your phone when a bird is detected.
* Create an automation in Home Assistant
* Add the `Event Received-->Object Detection` trigger
* Add the `Send a notification message` action
* Choose the device that should receive the message
* Set the `Message` field to `A {% for obj in trigger.to_state.attributes.objects %}{{ obj.species if obj.species is defined and obj.species else obj.class_name }}{% if not loop.last %} and {% endif %}{% endfor %} is visiting the bird feeder.`.
* Save the automation as `Bird detection` or whatever name you prefer.

That should be it. You shoud now receive messages on the chosen device when the software is running. If it's configured correctly of course.

### Getting the detection models
RTSP Detect currently requires two models to run. The Yolo26 model (for general object detection) and the Pajaritos Bird Species model with the accompanying metadata json file (for optional bird species detection when a bird is detected). Place the models wherever you want just remember to set the paths in the `config.ini` file.

#### Exporting the yolo26s model
We need the `yolo26s.pt` (or any other size variant if you prefer) object detection model exported as an ONNX without the TopK layer (as it requires a version of OpenCV that is newer than even the official Ubuntu 26.04 includes).

Here's how to export it using the Ultralytics Python package. The following assumes you have Python3 installed with virtual environment support:
```
$ python3 -m venv .venv
$ source .venv/bin/activate
$ pip install ultralytics
$ yolo export model=yolo26s.pt format=onnx imgsz=640 opset=12
```
This should give you the necessary yolo26s.onnx file. You can delete the Python3 `.venv` folder and the `yolo26s.pt` file again after the export has completed. You only need the `yolo26s.onnx` file.

#### Downloading the Pajaritos Bird Species model
You can grab the required metadata json and the ONNX model at [huggingface](https://huggingface.co/pajaritos/bird-species-eu-nw). You need the `metadata.json` file and the `model.onnx` file from the onnx folder.

## Compile

### Prerequisites
```
$ sudo apt-get update
$ sudo apt-get install -y build-essential cmake pkg-config git curl libmosquitto-dev libopencv-dev
```

### Building
```
$ mkdir build
$ cd build
$ cmake ..
$ make
```

## Running
```
$ ./rtspdetect ../config/config.ini
```
