import { app, BrowserWindow, ipcMain } from 'electron';
import { spawn, ChildProcessWithoutNullStreams } from 'child_process';
import path from 'path';

let mainWindow: BrowserWindow | null = null;
let prosesAktif: ChildProcessWithoutNullStreams | null = null;

// Fungsi otomatis memilih lokasi folder bin (saat coding vs saat sudah jadi .exe)
function ambilPathBin(namaFile: string): string {
  if (app.isPackaged) {
    return path.join(process.resourcesPath, 'bin', namaFile);
  }
  return path.join(__dirname, '..', 'bin', namaFile);
}

function buatJendela() {
  mainWindow = new BrowserWindow({
    width: 960,
    height: 620,
    title: 'IfonFix Service Tool v1.0',
    backgroundColor: '#0f172a',
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false
    }
  });

  mainWindow.setMenuBarVisibility(false);
  mainWindow.loadFile(path.join(__dirname, '..', 'src', 'index.html'));
}

app.whenReady().then(buatJendela);

app.on('window-all-closed', () => {
  if (prosesAktif) prosesAktif.kill();
  if (process.platform !== 'darwin') app.quit();
});

// Menerima perintah klik tombol dari tampilan HTML
ipcMain.on('jalankan-engine', (event, argumen: string[]) => {
  if (prosesAktif) {
    event.sender.send('log-engine', '[WARNING] Proses lain masih berjalan. Klik Stop terlebih dahulu.');
    return;
  }

  const lokasiExe = ambilPathBin('engine.exe');

  prosesAktif = spawn(lokasiExe, argumen);

  prosesAktif.stdout.on('data', (data: Buffer) => {
    const baris = data.toString().split(/\r?\n/);
    for (const teks of baris) {
      if (teks.trim()) {
        event.sender.send('log-engine', teks.trim());
      }
    }
  });

  prosesAktif.stderr.on('data', (data: Buffer) => {
    event.sender.send('log-engine', `[ERROR] ${data.toString().trim()}`);
  });

  prosesAktif.on('close', (kode) => {
    prosesAktif = null;
    event.sender.send('status-selesai', kode);
  });
});

// Menghentikan proses C++ secara paksa jika tombol Stop diklik
ipcMain.on('hentikan-engine', (event) => {
  if (prosesAktif) {
    prosesAktif.kill();
    prosesAktif = null;
    event.sender.send('log-engine', '[WARNING] Proses dihentikan oleh pengguna.');
    event.sender.send('status-selesai', -1);
  }
});

// Menerima perintah ADB atau Fastboot dari tombol UI
ipcMain.on('jalankan-adb-fastboot', (event, alat: 'adb' | 'fastboot', argumen: string[]) => {
  if (prosesAktif) {
    event.sender.send('log-engine', '[WARNING] Proses lain masih berjalan. Klik Stop terlebih dahulu.');
    return;
  }

  const namaExe = alat === 'adb' ? 'adb.exe' : 'fastboot.exe';
  const lokasiExe = ambilPathBin(namaExe);



  event.sender.send('log-engine', `[INFO] Menjalankan perintah ${alat.toUpperCase()}...`);
  prosesAktif = spawn(lokasiExe, argumen);

  prosesAktif.stdout.on('data', (data: Buffer) => {
    const baris = data.toString().split(/\r?\n/);
    for (const teks of baris) {
      if (teks.trim()) {
        event.sender.send('log-engine', `[OK] ${teks.trim()}`);
      }
    }
  });

  // Fastboot sering mengirimkan hasil informasi lewat stderr
  prosesAktif.stderr.on('data', (data: Buffer) => {
    const baris = data.toString().split(/\r?\n/);
    for (const teks of baris) {
      if (teks.trim()) {
        event.sender.send('log-engine', `[INFO] ${teks.trim()}`);
      }
    }
  });

  prosesAktif.on('error', (err) => {
    prosesAktif = null;
    event.sender.send('log-engine', `[ERROR] File ${namaExe} tidak ditemukan di folder bin\\ (${err.message})`);
    event.sender.send('status-selesai', -1);
  });

  prosesAktif.on('close', (kode) => {
    prosesAktif = null;
    event.sender.send('status-selesai', kode);
  });
});

