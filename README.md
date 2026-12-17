IfonFix Hardware & Mobile Diagnostic Tool

A cross-language desktop diagnostic utility built with TypeScript (Electron + Tailwind CSS) for the user interface and C++ (Native Windows API) for low-level USB serial communication and hardware detection.

🚀 Key Features

• Native Windows USB & COM Port Scanner: Real-time detection of MediaTek VCOM / BROM serial ports using Windows SetupAPI.
• Low-Level Serial Handshake & Hardware Read: Communicates directly over CreateFileA serial streams to execute BROM handshakes and read hardware chipset IDs (GET_HW_CODE) and security configuration registers (GET_TARGET_CONFIG - SBC/SLA/DAA) safely in read-only mode.
• ADB & Fastboot Diagnostics Integration: Built-in process wrapper for scanning connected Android devices (adb devices -l), querying Fastboot variables (fastboot getvar all), and managing device reboot states.
• Real-Time IPC Log Streaming: Non-blocking asynchronous process spawning (child_process) with color-coded live console output.

🛠️ Tech Stack

• Frontend / Desktop Shell: TypeScript, Electron, HTML5, Tailwind CSS (v4)
• Hardware Engine: C++17, Windows API (windows.h, setupapi.h), MinGW-w64 (g++)
• CLI Utilities: Android SDK Platform Tools (adb, fastboot)

📦 Project Structure

Tampilkan Kode
Download diagram SVG

🔧 How to Build from Source (Windows)

1. Clone the repository:bash
git clone https://github.com/USERNAME_ANDA/ifonfix-diagnostic-tool.git
cd ifonfix-diagnostic-tool
Gunakan kode dengan hati-hati.
2. Install Node.js dependencies:bash
npm install
Gunakan kode dengan hati-hati.
3. Compile the C++ Hardware Engine:
(Requires MinGW-w64 / g++ in your Windows PATH)bash
mkdir bin
g++ -static cpp-engine/engine.cpp -o bin/engine.exe -lsetupapi -luuid
Gunakan kode dengan hati-hati.
4. Run in Development Mode:bash
npx tsc
npx @tailwindcss/cli -i ./src/input.css -o ./dist/output.css
npx electron dist/main.js
Gunakan kode dengan hati-hati.

🤝 Contributing

Contributions, issues, and feature requests are welcome! Feel free to fork this repository and submit a Pull Request to add support for additional chipset diagnostics (such as Qualcomm EDL detection or Linux/macOS serial port support).

📄 License

Distributed under the MIT License. See LICENSE for more information.