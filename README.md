# ABSENSIRFIDSMADU
1️⃣ registrasiKartu.ino

👉 Digunakan untuk registrasi awal kartu RFID.
Saat kartu di-scan, program ini akan menyimpan UID kartu beserta data identitas siswa (nama, kelas, dan lainnya) ke dalam database (Google Sheet).
File ini dijalankan melalui aplikasi Arduino IDE.

2️⃣ sistemAbsensi.ino
👉 Ini adalah program utama absensi RFID.
Menghubungkan Arduino dan modul RFID dengan WebApp (Google Apps Script).

Saat kartu RFID di-scan, sistem akan mengirim data absensi (UID, nama, tanggal, waktu, status datang/pulang) ke Google Sheet.
File ini juga diupload melalui Arduino IDE.

3️⃣ Folder WEBAPP SCRIPT (.gs, index.html, my.ini, dll)

Merupakan sistem WebApp berbasis Google Apps Script, terdiri dari:

File	Fungsi
Code.gs	Mengelola koneksi antara perangkat (Arduino) dan Google Sheet sebagai database
index.html	Tampilan web untuk monitoring hasil absensi siswa/guru secara real-time
