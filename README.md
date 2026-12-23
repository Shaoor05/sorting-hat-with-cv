# Sorting Hat with CV

An interactive **IoT + Browser Computer Vision** Sorting Hat that detects when it's placed on someone's head, scans their appearance via webcam, speaks an expressive Sorting Hat commentary, and assigns them to one of four robotics games:

- **RoboSoccer**
- **Hexabot**
- **Mars Rover**
- **PiDog**

## How It Works

1. **ESP8266 / NodeMCU** ([`sorting_hat/sorting_hat.ino`](sorting_hat/sorting_hat.ino)) polls an ultrasonic sensor (`D1`/`D2`).
2. When someone is detected within `10 cm`, it lights the yellow status LED (`D8`), sends `POST /trigger` to the local Express server, and flickers 6 LEDs (`D0, D3, D4, D5, D6, D7`).
3. **Express Server** ([`server.js`](server.js)) broadcasts a real-time Server-Sent Event (`/events`) to the browser UI.
4. **Web UI** ([`public/index.html`](public/index.html)) opens the webcam, analyzes outfit color, crown/hair tone, and lighting aura using HTML5 `<canvas>`, picks a game, speaks an expressive multi-beat commentary using Web Speech API (or plays an MP3 clip), and stops the camera automatically.

## Setup

### 1. Start the Server

```bash
npm install
node server.js
```

Open **`http://localhost:3000`** (Microsoft Edge recommended for built-in Natural Neural voices).

Click **Scan & Sort** once to grant webcam and audio permissions for automatic hat triggers.

### 2. Flash the ESP8266 / NodeMCU

1. Open `sorting_hat/sorting_hat.ino` in the Arduino IDE.
2. Replace `YOUR_WIFI_SSID`, `YOUR_WIFI_PASSWORD`, and `YOUR_PC_LOCAL_IP` (find yours with `ipconfig` on Windows or `ifconfig` on macOS/Linux).
3. Select your ESP8266/NodeMCU board and COM port, then upload.
4. Open Serial Monitor at **`115200`** baud to view Wi-Fi status, distance readings, and HTTP response codes.

### Pinout

| Component | NodeMCU Pin |
| --- | --- |
| Ultrasonic `TRIG` | `D1` (GPIO 5) |
| Ultrasonic `ECHO` | `D2` (GPIO 4) |
| Solid yellow LED | `D8` (GPIO 15) |
| 6 flickering LEDs | `D0, D3, D4, D5, D6, D7` (GPIO 16, 0, 2, 14, 12, 13) |
