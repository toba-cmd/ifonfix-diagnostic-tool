import { contextBridge, ipcRenderer } from 'electron';

contextBridge.exposeInMainWorld('toolAPI', {
  jalankanEngine: (argumen: string[]) => ipcRenderer.send('jalankan-engine', argumen),
  jalankanAdbFastboot: (alat: 'adb' | 'fastboot', argumen: string[]) =>
    ipcRenderer.send('jalankan-adb-fastboot', alat, argumen),
  hentikanEngine: () => ipcRenderer.send('hentikan-engine'),
  onLog: (callback: (pesan: string) => void) => {
    ipcRenderer.on('log-engine', (_event, pesan) => callback(pesan));
  },
  onSelesai: (callback: (kode: number) => void) => {
    ipcRenderer.on('status-selesai', (_event, kode) => callback(kode));
  }
});
