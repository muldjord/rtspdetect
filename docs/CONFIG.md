# Configuration ini description
The following describes each individual option that you can set in the `config.ini` for `rtspdetect`. Be sure to check out `config.ini.example` for a good starting point when creating your `config.ini`.

### Section `rtsp`
* The rtsp URL of the rtsp video stream you wish to run the detection on.

`url = rtsp://YOURCAMIP:8554/cam`

* Set whether to use TCP or not. Will try to use UDP if set to `false`.

`use_tcp = true`

* Process every Nth frame from the rtsp stream. The lower you set this the more demanding the detection will be on your CPU. Also keep in mind that motion detection is done on consecutive frames relative to this option. The more frames you process per second the lower the detected motion percentage will be for any moving object due to it then moving less per frame.

`frame_skip = 15`

* rtsp connection timeout when the software starts. Will quit after this amount of time has passed if a successful rtsp connection could not be made.

`timeout_seconds = 30`

* If the rtsp stream disconnects the software will try to reconnect again after this many seconds.

`reconnect_seconds = 5`

### Section `motion`
* Set whether motion detection is enabled or not. When enabled a simple motion detection algorithm will be the first line of detection before running any YOLO or bird species inference. This is very useful to keep the CPU usage low when no objects are moving in the stream.

`enabled = true`

* Set the pixel intensity threshold before it is considered a pixel with motion. Value goes from 0-255 where 255 basically requires a pixel to switch from entirely black to entirely white in order to be considered changed.

`pixel_threshold = 10`

* The minimum percentage threshold for the amount of changed pixels for motion detection to be positive in any given motion detection area.

`min_changed_percent = 2.0`

* YOLO object inference will start running and keep running this long after motion has been detected in any given area. Each time motion is detected this active period will be prolonged to this value.

`yolo_active_seconds = 30`

### Section `detection`
The path to the YOLO ONNX model file.

`yolo_onnx_path = /opt/rtspdetect/models/yolo26s.onnx`

Only act on object detection for these classes. Leave empty to act on all objects.

`yolo_include_objects = bird,cat`

Set this to the width and height you exported the YOLO ONNX model as.
```
yolo_input_width = 640
yolo_input_height = 640
```

When an object is detected the confidence of the detection has to be above this threshold for the object to be accepted.

`yolo_confidence_threshold = 0.70`

Just leave this as is. It tell the YOLO model the threshold for removing areas that are overlapping during inference to avoid detecting the same object twice.

`yolo_nms_threshold = 0.45`

When a bird is detected by the YOLO model the software can then do a species detection using the Pajaritos Bird Species model. This enables or disables that step. If disabled the result will simply be `bird`.

`bird_species_enabled = true`

Path to the ONNX model

`bird_species_onnx_path = /opt/rtspdetect/models/bird-species-eu-nw.onnx`

Path to the accompanying ONNX model metadata file. This has all of the bird name mappings.

`bird_species_metadata_path = /opt/rtspdetect/models/bird-species-eu-nw-metadata.json`

Only include a bird species detection if it is above this confidence threshold.

`bird_species_confidence_threshold = 0.70`

### Section `mqtt`
Sets whether an MQTT message is published to the configured MQTT broker when an object has been detected.

`enabled = true`

The host of the MQTT broker. If you are using Home Assistant with the included Mosquitto broker it's simply the Home Assistant machine IP.

`host = MQTTHOSTIP`

The port the broker is listening on.

`port = 1883`

The Home Assistant user name you've configured to receive the MQTT messages. Just create a Home Assistant local only user with no admin rights and it will work.

`username = YOURUSER`

The Home Assistant user password. Do NOT use an important password for this. But do make sure it lives up to secure password standards.

`password = YOURPASS`

Just leave these as is. It's just some device naming stuff needed in Home Assistant.
```
client_id = rtspdetect
base_topic = rtspdetect

discovery_prefix = homeassistant
device_id = rtspdetect
device_name = RTSP Stream ONNX Detector
```

I'm not sure what this does. But try setting it to false if the device doesn't show up in Home Assistant.

`publish_initial_off = true`

Sets the cooldown period after an MQTT message has been send to the configured MQTT broker. This cooldown ensures that you have time to process it in peace before a new one potentially comes up.

`cooldown_seconds = 20`

### Section `export`
Sets whether to export each detection as a JPEG. It will export using the filename `date-object-area.jpg`.

`enabled = false`

The export path for the exported JPEGs.

`path = PATH`

### `motionareaN`sections
Each of these define an area that will be processed for motion detection. So if a bird often lands on a specific static branch you could add that area. Add as many as you like starting at `[motionarea1]` then `[motionarea2]` and so on. x/y are the top-left pixel coordinates. w/h are the width and height expanding rightwards and down from the x/y coordinate.
```
[motionarea1]
x = 1051
y = 161
w = 333
h = 92

[motionarea2]
x = 1171
y = 313
w = 143
h = 141
```

### `yoloareaN`sections
Each of these define an area that will be processed for YOLO object inference when motion is detected. x/y are the top-left pixel coordinates. w/h are the width and height expanding rightwards and down from the x/y coordinate. It's best to keep the sizes of these areas at either the same height or width of the YOLO input width and / or height. It will be scaled to fit (but keep aspect ratio) before being send to the YOLO inference model.
```
[yoloarea1]
x = 800
y = 150
w = 640
h = 480

[yoloarea2]
x = 736
y = 596
w = 640
h = 480
```
