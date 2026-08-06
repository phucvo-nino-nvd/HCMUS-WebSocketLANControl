# HCMUS WebSocket LAN Control

A comprehensive remote computer control and monitoring system over LAN using WebSocket. The project includes a C++ backend and React frontend for complete system management and monitoring.

## Overview

This project enables remote computer control and monitoring through a modern web interface. The system uses WebSocket for real-time communication between client and server, supporting powerful features such as:

- Network device scanning and discovery on LAN
- Low-latency screen streaming (H.264 + WebCodecs API)
- Remote mouse and keyboard control
- Remote file management (upload, download, delete)
- System process management
- Keystroke monitoring (keylogger)
- WiFi management
- Real-time system information (CPU, RAM, Disk)

## Project Structure

```
.
├── backend/          # C++ WebSocket Server
│   ├── include/      # Header files
│   ├── src/          # Source files
│   ├── main.cpp      # Entry point
│   └── CMakeLists.txt
│
└── frontend/         # React Web Application
    ├── public/       # Static files
    ├── src/          # React components
    │   ├── components/
    │   ├── App.js
    │   └── index.js
    └── package.json
```

## Architecture

Layered flow: the React frontend talks to the C++ server over a single WebSocket (`ws://ip:8080`). The server accepts connections, hands each to a `Session`, queues incoming messages on a thread `Pool`, and the `Dispatcher` routes them to feature modules. Continuous streams (screen, keylogger) are pushed back to subscribed clients via `Pub/Sub`.

```mermaid
flowchart TB
    subgraph FE["Frontend — React App"]
        UI["Dashboard UI<br/>(components / sidebar)"]
        WSC["WebSocket Client<br/>(ws://ip:8080)"]
        DEC["WebCodecs Decoder<br/>(VideoDecoder)"]
        RC["Remote Control<br/>(mouse / keyboard)"]
    end

    subgraph BE["Backend — C++ / Boost.Beast + Asio"]
        SRV["Server<br/>(TCP listen, clients)"]
        SES["Session<br/>(WS handshake, R/W)"]
        POOL["Thread Pool<br/>(task queue, workers)"]
        DISP["Dispatcher<br/>(parse text/binary, route)"]
        PS["Pub / Sub<br/>(topic broadcast)"]
    end

    subgraph MOD["Modules"]
        M["File Manager · Process Manager · Screen Streaming · MK Control<br/>Keylogger · WiFi Scanner · System Info · Power Control · Hiding"]
    end

    subgraph OS["Windows OS Layer"]
        API["Win32 · WTS · GDI+ · DXGI / D3D11 · Media Foundation · Shell32 · ws2_32"]
    end

    UI --> WSC
    WSC <-->|"binary stream / JSON cmds"| SRV
    SRV --> SES --> POOL --> DISP
    DISP --> PS
    DISP -->|"run module handler"| MOD
    PS -->|"publish"| WSC
    DEC --> UI
    RC --> WSC
    MOD -->|"system calls"| API
```

### Screen Streaming Pipeline (real-time)

```mermaid
flowchart LR
    A["Screen Capture<br/>(DXGI / D3D11)"] -->|"~30 fps BGRA"| B["Color Convert<br/>(BGRA → NV12)"]
    B -->|"NV12"| C["H.264 Encode<br/>(Media Foundation MFT)"]
    C -->|"H.264"| D["Binary WS Frames<br/>(port 8080)"]
    D -->|"binary"| E["WebCodecs Decoder<br/>(VideoDecoder)"]
    E -->|"decode"| F["Canvas Render<br/>(drawImage)"]
```

## Backend (C++ Server)

### System Requirements
- Windows OS
- CMake 3.10+
- C++17 compiler (MSVC, MinGW-w64)
- Boost 1.89.0

### Backend Features
- WebSocket server using Boost.Beast
- Thread pool for request handling
- Pub/Sub pattern for real-time notifications
- Modules: File Manager, Process Manager, Screen Streaming, Keylogger, WiFi Scanner, System Info
- H.264 video encoding (screen capture)

### Build & Run

```bash
cd backend
mkdir build && cd build
cmake ..
cmake --build .
./main
```

Server will run on `ws://0.0.0.0:8080`

## Frontend (React Application)

### Requirements
- Node.js 16+
- npm or yarn

### Frontend Features
- Modern dashboard with sidebar navigation
- Real-time screen streaming with WebCodecs API
- Canvas-based remote control (mouse & keyboard)
- File browser with drag & drop
- Process manager with filtering
- Network scanner with auto-discovery
- Video recording and snapshot capture

### Installation & Run

```bash
cd frontend
npm install
npm start
```

Application will open at `http://localhost:3000`

### Production Build

```bash
npm run build
```

## Tech Stack

### Backend
- **C++17**: Core language
- **Boost.Beast**: WebSocket & HTTP server
- **Boost.Asio**: Async I/O
- **Windows API**: System operations, screen capture
- **Media Foundation (MFT)**: H.264 video encoding

### Frontend
- **React 19**: UI framework
- **WebSockets**: Real-time communication
- **WebCodecs API**: Hardware-accelerated video decoding
- **Canvas API**: Remote control rendering
- **Lucide React**: Modern icon set
- **CSS Modules**: Component styling

## Connection Setup

1. Run the backend server on the machine to be controlled
2. Open the frontend web app on the controlling machine
3. Enter the server's IP:PORT address (default: `ws://192.168.x.x:8080`)
4. Start using the features

## WebSocket Protocol

Server supports both binary and text messages:
- **Binary**: Video frames (H.264)
- **Text**: JSON-based commands and responses

Example command:
```json
{
  "type": "process_list",
  "action": "get"
}
```

## Security

**Note**: This project is designed for educational and research purposes. It should not be used in production environments without proper security measures:
- No authentication/authorization
- No end-to-end encryption
- Should only be used on trusted LAN networks

## Contributing

This project is developed by HCMUS students. All contributions are welcome!
