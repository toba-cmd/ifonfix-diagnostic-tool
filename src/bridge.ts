import { spawn } from 'child_process';
import path from 'path';

function jalankanEngineCpp(argumen: string[], onLog: (pesan: string) => void): Promise<void> {
  return new Promise((resolve, reject) => {
    // Mengarah ke folder bin\engine.exe
    const lokasiExe = path.join(__dirname, '..', 'bin', 'engine.exe');

    const prosesCpp = spawn(lokasiExe, argumen);

    // 1. Tangkap output teks normal (std::cout) secara real-time
    prosesCpp.stdout.on('data', (data: Buffer) => {
      const barisTeks = data.toString().trim();
      if (barisTeks) {
        onLog(barisTeks);
      }
    });

    // 2. Tangkap jika ada pesan error dari sistem
    prosesCpp.stderr.on('data', (data: Buffer) => {
      onLog(`[SYSTEM ERROR] ${data.toString().trim()}`);
    });

    // 3. Deteksi saat engine.exe selesai bekerja
    prosesCpp.on('close', (kodeKeluar: number) => {
      if (kodeKeluar === 0) {
        resolve();
      } else {
        reject(new Error(`Engine berhenti dengan kode error: ${kodeKeluar}`));
      }
    });
  });
}

// --- CONTOH PENGGUNAAN SAAT TOMBOL DIKLIK ---
async function tombolEraseFrpDiklik() {
  console.log('Memulai proses...');
  
  try {
    await jalankanEngineCpp(['--erase-frp'], (logDariCpp) => {
      console.log('Layar Log UI ->', logDariCpp);
    });
    
    console.log('Semua tugas selesai!');
  } catch (err) {
    console.error('Proses gagal:', err);
  }
}

tombolEraseFrpDiklik();
