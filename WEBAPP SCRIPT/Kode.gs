var SS = SpreadsheetApp.openById('1qahBKfv-SnDBS5aUwR6eGPpGAJZ09UoVAFXdT_94d3c'); // <-- ID Spreadsheet
var hours = 0; // offset jam (sudah dihandle NTP di ESP, jadi biarkan 0)
var str = "";

// ==== WEB APP (UNTUK WEBSITE DASHBOARD) ====

// GANTI sesuai nama sheet absensi kamu
var SHEET_NAME = 'Sheet1'; // misal: 'ABSENSI', 'Sheet1', dsb.

function doGet(e) {
  return HtmlService.createTemplateFromFile('index') // <-- huruf kecil
    .evaluate()
    .setTitle('Dashboard Absensi RFID')
    .setXFrameOptionsMode(HtmlService.XFrameOptionsMode.ALLOWALL);
}

/**
 * Diambil dari server untuk ditampilkan di halaman (index.html)
 * Mengembalikan array of object:
 * [{tanggalIso, tanggalTampil, nama, kelas, jk, jamMasuk, jamPulang}, ...]
 */
function getAttendanceData() {
  var sheet = SS.getSheetByName(SHEET_NAME);
  if (!sheet) {
    throw new Error("Sheet '" + SHEET_NAME + "' tidak ditemukan. Cek nama sheet di Code.gs");
  }

  var lastRow = sheet.getLastRow();
  if (lastRow < 2) {
    return []; // tidak ada data
  }

  // Ambil data dari baris 2 sampai terakhir, kolom A–F
  var values = sheet.getRange(2, 1, lastRow - 1, 6).getValues();
  var data = [];

  for (var i = 0; i < values.length; i++) {
    var row = values[i];

    var tanggalRaw = row[0]; // kolom A: WAKTU
    var nama       = row[1] || "";
    var kelas      = row[2] || "";
    var jk         = row[3] || "";
    var jamMasuk   = row[4] || "";
    var jamPulang  = row[5] || "";

    var tanggalIso = "";
    var tanggalTampil = "";

    // === FORMAT TANGGAL ===
    if (tanggalRaw) {
      // Kalau benar-benar objek Date
      if (Object.prototype.toString.call(tanggalRaw) === "[object Date]" &&
          !isNaN(tanggalRaw.getTime())) {

        tanggalIso    = Utilities.formatDate(tanggalRaw, "Asia/Jakarta", "yyyy-MM-dd");
        tanggalTampil = Utilities.formatDate(tanggalRaw, "Asia/Jakarta", "dd/MM/yyyy");

      } else {
        // Kalau tersimpan sebagai teks, misal "2025/11/18" atau "2025-11-18"
        var t = String(tanggalRaw).trim();
        var parts = t.split(/[\/\-]/); // pisah dengan / atau -
        if (parts.length === 3) {
          var y = parts[0];
          var m = ("0" + parts[1]).slice(-2);
          var d = ("0" + parts[2]).slice(-2);
          tanggalIso    = y + "-" + m + "-" + d;   // untuk filter input[type=date]
          tanggalTampil = d + "/" + m + "/" + y;   // tampilan di tabel
        }
      }
    }

    // === FORMAT JAM MASUK & PULANG ===
    if (Object.prototype.toString.call(jamMasuk) === "[object Date]" &&
        !isNaN(jamMasuk.getTime())) {
      jamMasuk = Utilities.formatDate(jamMasuk, "Asia/Jakarta", "HH:mm:ss");
    }

    if (Object.prototype.toString.call(jamPulang) === "[object Date]" &&
        !isNaN(jamPulang.getTime())) {
      jamPulang = Utilities.formatDate(jamPulang, "Asia/Jakarta", "HH:mm:ss");
    }

    data.push({
      tanggalIso: tanggalIso,
      tanggalTampil: tanggalTampil,
      nama: nama,
      kelas: kelas,
      jk: jk,
      jamMasuk: jamMasuk,
      jamPulang: jamPulang
    });
  }

  return data;
}

// Fungsi test, DIPISAH dari getAttendanceData
function testGetAttendanceData() {
  var data = getAttendanceData();
  Logger.log(JSON.stringify(data, null, 2));
}

// ==== API UNTUK ESP (TETAP) ====

function doPost(e) {
  var parsedData;
  try {
    parsedData = JSON.parse(e.postData.contents);
  } catch (f) {
    return ContentService.createTextOutput("Error parsing request: " + f.message);
  }

  if (parsedData !== undefined) {
    var sheet = SS.getSheetByName(parsedData.sheet_name);
    
    // Ambil waktu server (Apps Script)
    var Curr_Date = new Date(new Date().setHours(new Date().getHours() + hours));
    var Curr_Day = Utilities.formatDate(Curr_Date, "Asia/Jakarta", 'yyyy/MM/dd');

    // --- DECODE & BERSIHKAN DATA DARI ESP ---
    var rawValues = decodeURIComponent(parsedData.values);
    var dataArr = rawValues.split(",");
    for (var i = 0; i < dataArr.length; i++) {
      dataArr[i] = dataArr[i].replace(/[^\x20-\x7E]/g, "").trim(); // hapus karakter aneh
    }

    var nama = dataArr[0];
    var kelas = dataArr[1];
    var jenis_kelamin = dataArr[2];
    var waktuScan = dataArr[3];
    var statusScan = dataArr[4];

    // --- PROSES ABSENSI ---
    switch (parsedData.command) {
      case "log_attendance":
        var data = sheet.getDataRange().getValues();
        var rowNumToUpdate = -1;

        for (var r = 1; r < data.length; r++) {
          var rowDate = Utilities.formatDate(new Date(data[r][0]), "Asia/Jakarta", "yyyy/MM/dd");
          var rowName = (data[r][1] || "").trim();
          if (rowDate == Curr_Day && rowName == nama) {
            rowNumToUpdate = r + 1;
            break;
          }
        }

        if (rowNumToUpdate != -1) {
          if (statusScan == "Pulang") {
            sheet.getRange(rowNumToUpdate, 6).setValue(waktuScan); // Kolom F
            str = "Success: Update Pulang";
          } else {
            str = "Success: Already Masuk";
          }
        } else {
          var newRowData = [];
          if (statusScan == "Masuk") {
            newRowData = [Curr_Day, nama, kelas, jenis_kelamin, waktuScan, ""];
            str = "Success: Insert Masuk";
          } else {
            newRowData = [Curr_Day, nama, kelas, jenis_kelamin, "", waktuScan];
            str = "Success: Insert Pulang (No Masuk)";
          }
          sheet.appendRow(newRowData);
        }

        SpreadsheetApp.flush();

        // Urutkan berdasar KELAS (C) lalu NAMA (B)
        var lastRow = sheet.getLastRow();
        if (lastRow > 1) {
          sheet.getRange(2, 1, lastRow - 1, 6)
               .sort([{column: 3, ascending: true}, {column: 2, ascending: true}]);
        }
        break;

      default:
        str = "Error: Command not recognized";
        break;
    }

    return ContentService.createTextOutput(str);
  } else {
    return ContentService.createTextOutput("Error! Request body empty or wrong format.");
  }
}
