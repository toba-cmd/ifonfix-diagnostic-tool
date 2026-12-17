#include <windows.h>
#include <initguid.h>
#include <setupapi.h>
#include <devguid.h>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <thread>
#include <chrono>
#include <cstdint>

// 1. Fungsi memindai COM Port MediaTek di Device Manager
std::string cariPortMediaTek() {
    HDEVINFO hDevInfo = SetupDiGetClassDevsA(&GUID_DEVCLASS_PORTS, NULL, NULL, DIGCF_PRESENT);
    if (hDevInfo == INVALID_HANDLE_VALUE) return "";

    SP_DEVINFO_DATA devInfoData;
    devInfoData.cbSize = sizeof(SP_DEVINFO_DATA);

    for (DWORD i = 0; SetupDiEnumDeviceInfo(hDevInfo, i, &devInfoData); i++) {
        char namaPerangkat[256];
        if (SetupDiGetDeviceRegistryPropertyA(
                hDevInfo, &devInfoData, SPDRP_FRIENDLYNAME, NULL,
                (PBYTE)namaPerangkat, sizeof(namaPerangkat), NULL)) {
            
            std::string namaStr(namaPerangkat);
            if (namaStr.find("MediaTek") != std::string::npos || 
                namaStr.find("MTK") != std::string::npos || 
                namaStr.find("PreLoader") != std::string::npos) {
                
                SetupDiDestroyDeviceInfoList(hDevInfo);
                return namaStr;
            }
        }
    }

    SetupDiDestroyDeviceInfoList(hDevInfo);
    return "";
}

// 2. Fungsi membuka jalur komunikasi Serial Windows (CreateFileA)
HANDLE bukaSerialPort(const std::string& namaCom) {
    std::string pathPort = "\\\\.\\" + namaCom;

    HANDLE hSerial = CreateFileA(
        pathPort.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );

    if (hSerial == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;

    DCB dcbSerialParams = {0};
    dcbSerialParams.DCBlength = sizeof(dcbSerialParams);
    if (!GetCommState(hSerial, &dcbSerialParams)) {
        CloseHandle(hSerial);
        return INVALID_HANDLE_VALUE;
    }

    dcbSerialParams.BaudRate = CBR_115200;
    dcbSerialParams.ByteSize = 8;
    dcbSerialParams.StopBits = ONESTOPBIT;
    dcbSerialParams.Parity   = NOPARITY;
    SetCommState(hSerial, &dcbSerialParams);

    COMMTIMEOUTS timeouts = {0};
    timeouts.ReadIntervalTimeout         = 50;
    timeouts.ReadTotalTimeoutConstant    = 500;
    timeouts.ReadTotalTimeoutMultiplier  = 10;
    timeouts.WriteTotalTimeoutConstant   = 500;
    timeouts.WriteTotalTimeoutMultiplier = 10;
    SetCommTimeouts(hSerial, &timeouts);

    return hSerial;
}

// Fungsi bantu kirim 1 byte dan terima 1 byte balasan
bool tukarByte(HANDLE hSerial, uint8_t kirim, uint8_t& terima) {
    DWORD bytesWritten = 0, bytesRead = 0;
    if (!WriteFile(hSerial, &kirim, 1, &bytesWritten, NULL) || bytesWritten != 1) return false;
    if (!ReadFile(hSerial, &terima, 1, &bytesRead, NULL) || bytesRead != 1) return false;
    return true;
}

// Fungsi bantu membaca tepat N byte dari serial port
bool bacaBytes(HANDLE hSerial, uint8_t* buffer, DWORD jumlah) {
    DWORD totalTerbaca = 0;
    while (totalTerbaca < jumlah) {
        DWORD dibaca = 0;
        if (!ReadFile(hSerial, buffer + totalTerbaca, jumlah - totalTerbaca, &dibaca, NULL) || dibaca == 0) {
            return false;
        }
        totalTerbaca += dibaca;
    }
    return true;
}

// 3. Fungsi Handshake BROM MediaTek (0xA0 0x0A 0x50 0x05)
bool lakukanHandshakeBrom(HANDLE hSerial) {
    const uint8_t urutanKirim[4] = {0xA0, 0x0A, 0x50, 0x05};
    const uint8_t urutanHarap[4] = {0x5F, 0xF5, 0xAF, 0xFA};

    for (int i = 0; i < 4; i++) {
        uint8_t balasan = 0;
        if (!tukarByte(hSerial, urutanKirim[i], balasan) || balasan != urutanHarap[i]) {
            return false;
        }
    }
    return true;
}

// 4. Baca Kode Chipset Asli (Perintah BROM 0xFD - GET_HW_CODE)
uint16_t bacaKodeChipset(HANDLE hSerial) {
    uint8_t echo = 0;
    if (!tukarByte(hSerial, 0xFD, echo) || echo != 0xFD) return 0;

    uint8_t buffer[4] = {0};
    if (!bacaBytes(hSerial, buffer, 4)) return 0;

    return (buffer[0] << 8) | buffer[1];
}

// 5. Baca Status Keamanan Bootrom (Perintah BROM 0xD8 - GET_TARGET_CONFIG)
bool bacaStatusKeamanan(HANDLE hSerial, uint32_t& targetConfig) {
    uint8_t echo = 0;
    if (!tukarByte(hSerial, 0xD8, echo) || echo != 0xD8) return false;

    // Balasan terdiri dari: 4 byte Target Config + 2 byte Status
    uint8_t buffer[6] = {0};
    if (!bacaBytes(hSerial, buffer, 6)) return false;

    targetConfig = (buffer[0] << 24) | (buffer[1] << 16) | (buffer[2] << 8) | buffer[3];
    return true;
}

// 6. Baca Nomor Seri Unik Prosesor / MEID (Perintah BROM 0xE1 - GET_MEID)
std::string bacaChipUid(HANDLE hSerial) {
    uint8_t echo = 0;
    if (!tukarByte(hSerial, 0xE1, echo) || echo != 0xE1) return "";

    // 2 byte pertama menunjukkan panjang data MEID (biasanya 16 byte / 0x0010)
    uint8_t lenBuf[2] = {0};
    if (!bacaBytes(hSerial, lenBuf, 2)) return "";
    uint16_t panjangMeid = (lenBuf[0] << 8) | lenBuf[1];

    if (panjangMeid == 0 || panjangMeid > 64) return "";

    // Baca isi byte MEID + 2 byte status di akhir
    uint8_t meidBuf[66] = {0};
    if (!bacaBytes(hSerial, meidBuf, panjangMeid + 2)) return "";

    std::ostringstream oss;
    for (uint16_t i = 0; i < panjangMeid; i++) {
        oss << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << (int)meidBuf[i];
    }
    return oss.str();
}

std::string terjemahkanChipset(uint16_t hwCode) {
    switch (hwCode) {
        case 0x0766: return "MT6765 (Helio P35 / G35)";
        case 0x0707: return "MT6762 (Helio P22)";
        case 0x0788: return "MT6771 (Helio P60 / P70)";
        case 0x0813: return "MT6768 (Helio G85 / G80)";
        case 0x0959: return "MT6785 (Helio G90T / G95)";
        case 0x0321: return "MT6735";
        case 0x0335: return "MT6737";
        case 0x0699: return "MT6739";
        default:     return "MediaTek Chipset Lainnya";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "[ERROR] Perintah tidak diberikan." << std::endl;
        return 1;
    }

    std::cout << "[INFO] Menunggu perangkat MediaTek..." << std::endl;
    std::cout << "[INFO] Matikan HP, tahan Vol Up + Vol Down, lalu colok USB..." << std::endl;

    std::string portDitemukan = "";
    for (int percobaan = 0; percobaan < 150; percobaan++) {
        portDitemukan = cariPortMediaTek();
        if (!portDitemukan.empty()) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    if (portDitemukan.empty()) {
        std::cout << "[TIMEOUT] Waktu habis. Perangkat tidak terdeteksi." << std::endl;
        return 1;
    }

    std::cout << "[OK] Perangkat terdeteksi: " << portDitemukan << std::endl;

    size_t posAwal = portDitemukan.find("(COM");
    size_t posAkhir = portDitemukan.find(")", posAwal);
    std::string nomorCom = portDitemukan.substr(posAwal + 1, posAkhir - posAwal - 1);

    HANDLE hSerial = bukaSerialPort(nomorCom);
    if (hSerial == INVALID_HANDLE_VALUE) {
        std::cout << "[ERROR] Gagal membuka " << nomorCom << std::endl;
        return 1;
    }

    if (!lakukanHandshakeBrom(hSerial)) {
        std::cout << "[ERROR] Handshake gagal! Pastikan HP masuk mode BROM (bukan Preloader)." << std::endl;
        CloseHandle(hSerial);
        return 1;
    }
    std::cout << "[OK] BROM Handshake BERHASIL!" << std::endl;

    // 1. Baca Chipset
    uint16_t hwCode = bacaKodeChipset(hSerial);
    if (hwCode != 0) {
        std::cout << "[INFO] Hardware Code : 0x" << std::hex << std::uppercase 
                  << std::setw(4) << std::setfill('0') << hwCode << std::dec << std::endl;
        std::cout << "[INFO] Chipset       : " << terjemahkanChipset(hwCode) << std::endl;
    }

    // 2. Baca Status Keamanan (SBC / SLA / DAA)
    uint32_t targetConfig = 0;
    if (bacaStatusKeamanan(hSerial, targetConfig)) {
        bool sbcAktif = (targetConfig & 0x01) != 0; // Bit 0: Secure Boot Check
        bool slaAktif = (targetConfig & 0x02) != 0; // Bit 1: Serial Link Auth
        bool daaAktif = (targetConfig & 0x04) != 0; // Bit 2: Download Agent Auth

        std::cout << "[INFO] Target Config : 0x" << std::hex << std::uppercase 
                  << std::setw(8) << std::setfill('0') << targetConfig << std::dec << std::endl;
        std::cout << "[INFO] Secure Boot   : " << (sbcAktif ? "AKTIF (Enabled)" : "Nonaktif") << std::endl;
        std::cout << "[INFO] SLA Status    : " << (slaAktif ? "AKTIF (Enabled)" : "Nonaktif") << std::endl;
        std::cout << "[INFO] DAA Status    : " << (daaAktif ? "AKTIF (Butuh Auth Bypass)" : "Nonaktif (Langsung Flash)") << std::endl;
    }

    // 3. Baca Nomor Seri Unik Prosesor (MEID / Chip UID)
    std::string chipUid = bacaChipUid(hSerial);
    if (!chipUid.empty()) {
        std::cout << "[SUCCESS] Chip UID (MEID): " << chipUid << std::endl;
    } else {
        std::cout << "[WARNING] Chip UID tidak didukung atau diblokir oleh Bootrom ini." << std::endl;
    }

    CloseHandle(hSerial);
    std::cout << "[INFO] Selesai! Port ditutup dengan aman." << std::endl;
    return 0;
}
