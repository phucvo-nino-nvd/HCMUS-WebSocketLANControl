# Remote Control & Monitoring Dashboard

A comprehensive web-based interface for remote system administration, monitoring, and control. This project is built with React and utilizes modern web technologies for real-time performance.

## 🚀 Features

- **Network Scanner**: Scan and discover devices on the local network.
- **Screen Stream**: 
  - Real-time low-latency screen streaming using **H.264** and **WebCodecs API**.
  - Support for Webcam streaming.
  - Built-in screen recording and snapshot capabilities.
- **Remote Control**: 
  - Full mouse and keyboard control of the remote machine.
  - Interactive canvas-based input handling.
- **File Manager**: 
  - Browse remote file systems.
  - Upload, download, and delete files.
- **Process Manager**: Monitor and manage running system processes.
- **Keylogger**: Real-time keystroke monitoring (Security/Testing).
- **WiFi Tools**: Analyze and manage wireless network connections.
- **Media Library**: Built-in gallery to review saved snapshots and video recordings.

## 🛠️ Tech Stack

- **Frontend**: React 19
- **Styling**: CSS Modules, Lucide React (Icons)
- **Communication**: WebSockets (Binary & Text protocols)
- **Video**: WebCodecs API (`VideoDecoder`), Canvas API

## 📦 Installation

1. Clone the repository:
   ```bash
   git clone <repository-url>
   cd web
   ```

2. Install dependencies:
   ```bash
   npm install
   ```

## ▶️ Usage

### Development Mode
Runs the app in development mode. Open [http://localhost:3000](http://localhost:3000) to view it in the browser.

```bash
npm start
```

### Production Build
Builds the app for production to the `build` folder.

```bash
npm run build
```

## ⚠️ Disclaimer

This tool is designed for **educational purposes and authorized system administration only**. Usage of this software for attacking targets without prior mutual consent is illegal. It is the end user's responsibility to obey all applicable local, state, and federal laws. Developers assume no liability and are not responsible for any misuse or damage caused by this program.
