# LetterPunch V1 "Pocker"

Mesin catur (chess engine) berbasis protokol **UCI**, ditulis dalam C++ dalam satu file sumber.
LetterPunch hanya berisi "otak" catur: tidak ada papan grafis. Untuk bermain melawannya, sambungkan
ke aplikasi GUI catur (Cute Chess, Arena, Lucas Chess, dan sebagainya).

---

## Daftar isi

1. [Isi paket](#1-isi-paket)
2. [Mulai cepat](#2-mulai-cepat)
3. [Menyambungkan ke GUI catur](#3-menyambungkan-ke-gui-catur)
4. [Opsi UCI](#4-opsi-uci)
5. [Memakai engine lewat terminal](#5-memakai-engine-lewat-terminal)
6. [Build dari kode sumber](#6-build-dari-kode-sumber)
7. [Fitur dan cara kerja](#7-fitur-dan-cara-kerja)
8. [Hasil pengujian](#8-hasil-pengujian)
9. [Batasan](#9-batasan)
10. [Pemecahan masalah](#10-pemecahan-masalah)
11. [Struktur kode](#11-struktur-kode)
12. [Kredit dan lisensi](#12-kredit-dan-lisensi)

---

## 1. Isi paket

| File | Fungsi |
|---|---|
| `LetterPunch-V1-Pocker-linux-x86-64-v3` | Binary utama untuk Linux 64-bit. Untuk CPU sejak sekitar 2013 (AVX2/BMI2): Intel Haswell ke atas, AMD Zen/Excavator ke atas. |
| `LetterPunch-V1-Pocker-linux-x86-64-v2` | Binary cadangan untuk CPU 64-bit yang lebih tua (butuh POPCNT/SSE4.2). |
| `letterpunch.cpp` | Seluruh kode sumber engine. |
| `Makefile` | Skrip build untuk Linux, macOS, dan Windows (MinGW/MSYS2). |
| `README.md` | Dokumen ini. |

Kedua binary di atas dikompilasi **statis** (tidak butuh library tambahan) dengan `g++ 13`,
`-O3 -flto -fno-plt -DNDEBUG`. Binary hanya berjalan di **Linux x86-64**. Untuk Windows atau macOS,
build sendiri dari kode sumber (lihat [bagian 6](#6-build-dari-kode-sumber)).

---

## 2. Mulai cepat

### Linux

```bash
# 1. Beri izin eksekusi (izin ini sering hilang setelah download)
chmod +x LetterPunch-V1-Pocker-linux-x86-64-v3

# 2. Uji apakah engine berjalan
echo "uci" | ./LetterPunch-V1-Pocker-linux-x86-64-v3
```

Jika berjalan, keluarannya diawali baris berikut dan diakhiri `uciok`:

```
id name LetterPunch V1 Pocker
id author LetterPunch
option name Hash type spin default 64 min 1 max 65536
...
uciok
```

Jika muncul pesan `Illegal instruction`, CPU Anda terlalu lama untuk build v3.
Pakai file `...-x86-64-v2`.

Setelah itu lanjut ke [bagian 3](#3-menyambungkan-ke-gui-catur) untuk menyambungkannya ke GUI.

---

## 3. Menyambungkan ke GUI catur

Langkah umumnya sama di hampir semua GUI UCI:

1. Buka menu pengelolaan engine di GUI. Nama menunya bervariasi, biasanya "Engines", "Manage Engines", atau "Add Engine".
2. Pilih **Tambah / Install engine baru**.
3. Arahkan ke file binary LetterPunch.
4. Pilih tipe/protokol **UCI** bila diminta.
5. Buka pengaturan engine, lalu atur `Hash` dan `Threads` (lihat [bagian 4](#4-opsi-uci)).
6. Mulai game baru dan pilih LetterPunch sebagai lawan.

Beberapa GUI gratis yang umum dipakai:

| GUI | Platform | Catatan |
|---|---|---|
| Cute Chess | Linux, Windows, macOS | Cocok untuk bermain dan mengadu dua engine. |
| Lucas Chess | Windows (bisa lewat Wine di Linux) | Ramah pemula. |
| Arena | Windows (bisa lewat Wine di Linux) | Fitur analisis lengkap. |
| PyChess, Scid vs PC | Linux dan lainnya | Alternatif ringan. |

Karena binary yang disediakan untuk Linux, pada Windows atau macOS Anda perlu membangun
engine dulu dari kode sumber, lalu menunjuk GUI ke hasil build tersebut.

> Menu dan istilah persisnya berbeda antar-GUI dan antar-versi. Jika tampilan di GUI Anda tidak sama dengan langkah di atas, cari bagian "engine" di pengaturannya.

---

## 4. Opsi UCI

| Opsi | Jenis | Default | Rentang | Keterangan |
|---|---|---|---|---|
| `Hash` | angka (MB) | 64 | 1 sampai 65536 | Ukuran tabel transposisi. Nilai dibulatkan **ke bawah ke pangkat dua** (1000 MB menjadi 512 MB). Pakai 128, 256, 512, 1024, 2048, dan seterusnya. |
| `Threads` | angka | 1 | 1 sampai 256 | Jumlah thread pencarian (Lazy SMP). Isi sesuai jumlah core CPU Anda, sisakan satu core jika komputer dipakai untuk hal lain. |
| `Move Overhead` | angka (ms) | 30 | 0 sampai 5000 | Waktu cadangan per langkah untuk menutup delay GUI/jaringan. Naikkan ke 100 atau lebih jika engine sering kehabisan waktu. |
| `Clear Hash` | tombol | n/a | n/a | Mengosongkan tabel transposisi. |

**Rekomendasi cepat**

| Kebutuhan | Hash | Threads |
|---|---|---|
| Main santai di laptop | 256 | 2 sampai 4 |
| Permainan serius / analisis di PC | 1024 sampai 2048 | jumlah core fisik |
| Komputer lemah atau RAM kecil | 64 sampai 128 | 1 |

Aturan praktis: jangan memberi Hash lebih besar dari separuh RAM kosong.

### Mengatur tingkat kesulitan

LetterPunch **belum punya** opsi `UCI_LimitStrength` atau `UCI_Elo`. Jika engine terlalu kuat,
Anda bisa melemahkannya lewat GUI:

- beri waktu yang lebih sedikit untuk engine (time odds), misalnya engine 5 detik dan Anda 30 menit,
- batasi kedalaman atau jumlah node per langkah kalau GUI mendukungnya,
- pakai `Threads` = 1 dan `Hash` kecil.

---

## 5. Memakai engine lewat terminal

Engine membaca perintah UCI dari input standar. Ini berguna untuk menguji atau untuk
memakainya dari skrip.

### Perintah UCI yang didukung

| Perintah | Fungsi |
|---|---|
| `uci` | Menampilkan nama dan daftar opsi, diakhiri `uciok`. |
| `isready` | Dijawab `readyok`. |
| `ucinewgame` | Reset tabel hash dan riwayat untuk game baru. |
| `setoption name <nama> value <nilai>` | Mengubah opsi (lihat bagian 4). |
| `position startpos [moves ...]` | Mengatur posisi awal, opsional diikuti daftar langkah. |
| `position fen <FEN> [moves ...]` | Mengatur posisi dari notasi FEN. |
| `go ...` | Mulai berpikir (parameter di bawah). |
| `stop` | Menghentikan pencarian dan mengeluarkan `bestmove`. |
| `quit` | Keluar. |

Parameter `go` yang dikenali: `wtime`, `btime`, `winc`, `binc`, `movestogo`, `movetime`,
`depth`, `nodes`, `infinite`. Parameter `ponder`, `mate`, dan `searchmoves` belum didukung.

### Perintah tambahan (untuk debugging)

| Perintah | Fungsi |
|---|---|
| `go perft N` | Menghitung jumlah langkah legal sampai kedalaman N, dengan rincian per langkah. Berguna untuk menguji generator langkah. |
| `eval` | Menampilkan nilai evaluasi statis posisi saat ini (sentipion, dari sisi yang jalan). |
| `bench [kedalaman]` | Menjalankan 12 posisi uji sampai kedalaman tertentu (default 12), lalu mencetak total node dan waktu ke stderr. Contoh: `./LetterPunch bench 13 > /dev/null`. |

### Contoh sesi

```
$ ./LetterPunch-V1-Pocker-linux-x86-64-v3
uci
setoption name Hash value 256
setoption name Threads value 4
isready
position startpos moves e2e4 e7e5
go movetime 3000
```

Contoh keluaran selama berpikir:

```
info depth 18 seldepth 27 score cp 22 nodes 4123456 nps 2050000 hashfull 140 time 2011 pv g1f3 b8c6 ...
bestmove g1f3
```

Arti kolom `info`: `depth` kedalaman selesai, `seldepth` kedalaman maksimum yang pernah dijangkau,
`score cp` nilai dalam sentipion (100 sama dengan sekitar satu bidak, positif berarti menguntungkan sisi
yang jalan), `score mate N` berarti mat dalam N langkah, `nps` node per detik, `hashfull` isi
tabel hash dalam per mil, dan `pv` adalah variasi utama.

Contoh lain:

```
# Mat dalam 1
position fen 6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1
go depth 6

# Cek akurasi generator langkah (hasil benar: 4865609)
position startpos
go perft 5

# Dengan kontrol waktu 3 menit + 2 detik per langkah
position startpos
go wtime 180000 btime 180000 winc 2000 binc 2000
```

Jika input ditutup (EOF) saat pencarian dengan batas `depth`/`movetime` masih berjalan, engine
menunggu pencarian selesai dulu sebelum keluar, sehingga `bestmove` tetap tercetak. Untuk
`go infinite`, kirim `stop` atau `quit`.

---

## 6. Build dari kode sumber

Anda butuh compiler C++17 (GCC atau Clang) dan `make`.

```bash
make                    # build paling cepat untuk komputer ini (-march=native), hasil: LetterPunch
make ARCH=x86-64-v3     # build portabel untuk CPU sejak ~2013
make ARCH=x86-64-v2     # build portabel untuk CPU lama
make bench              # build lalu jalankan bench kedalaman 13
make clean
```

Pilihan `ARCH`:

| ARCH | Kapan dipakai |
|---|---|
| `native` | Binary dijalankan di komputer yang sama dengan tempat dibuat. Paling cepat, tetapi **jangan** disalin ke komputer lain. |
| `x86-64-v3` | Dibagikan ke komputer modern lain (AVX2/BMI2). |
| `x86-64-v2` | Dibagikan ke komputer lama. |

`x86-64-v3` memerlukan GCC 11 atau lebih baru (atau Clang yang setara).

### Linux

```bash
sudo apt install g++ make        # Debian/Ubuntu
make
```

### Windows (MSYS2 / MinGW-w64)

1. Pasang MSYS2, lalu di terminal "MSYS2 MINGW64" jalankan:
   `pacman -S mingw-w64-x86_64-gcc make`
2. Masuk ke folder berisi `letterpunch.cpp` dan `Makefile`, lalu jalankan `make`.
3. Hasilnya `LetterPunch.exe` (dikompilasi statis, tidak butuh DLL tambahan).

### macOS

Pasang Xcode Command Line Tools (`xcode-select --install`), lalu `make CXX=clang++`.

> Makefile dan build saya uji di **Linux** saja. Langkah untuk Windows dan macOS belum saya jalankan. Kode memakai fungsi bawaan GCC/Clang (`__builtin_popcountll`, `__builtin_bswap64`), jadi MSVC tidak didukung. Pada Mac dengan chip Apple Silicon (ARM), opsi `ARCH` yang bernama x86 tidak berlaku. Coba `make CXX=clang++ CXXFLAGS="-std=c++17 -O3 -DNDEBUG -pthread"`.

Catatan: saya sempat mencoba PGO (profile-guided optimization). Pada mesin uji saya hasilnya malah
lebih lambat, sehingga build standar tidak memakainya. Silakan coba sendiri di komputer Anda,
hasilnya bisa berbeda per CPU.

---

## 7. Fitur dan cara kerja

**Representasi papan**
- Bitboard 64-bit, serangan bidak luncur dengan *hyperbola quintessence* (tanpa tabel magic).
- Zobrist hashing, make-move dengan salin posisi (copy-make).
- Generator langkah pseudo-legal dengan pengecekan legalitas setelah langkah.

**Pencarian**
- Iterative deepening dengan jendela aspirasi.
- Negamax PVS (principal variation search).
- Tabel transposisi tanpa lock (aman untuk multi-thread).
- Null-move pruning, reverse futility, razoring, futility pruning, late move pruning.
- Late move reductions (LMR), ekstensi saat skak, internal iterative reduction.
- Quiescence search dengan SEE (static exchange evaluation) dan delta pruning.
- Pengurutan langkah: langkah dari tabel, tangkapan baik (MVV-LVA + SEE), killer, counter-move, history heuristic.
- Deteksi remis: aturan 50 langkah, pengulangan posisi, material tidak cukup (K vs K, K+perwira vs K).
- Multi-thread dengan Lazy SMP (semua thread berbagi satu tabel hash).

**Evaluasi** (tapered, antara midgame dan endgame)
- Nilai material dan tabel posisi bidak (PeSTO), dihitung secara inkremental.
- Pasangan gajah, bidak lewat (passed pawn), bidak terisolasi dan bidak ganda.
- Mobilitas kuda, gajah, benteng, dan menteri.
- Benteng di kolom terbuka dan semi-terbuka.
- Perisai bidak di depan raja dan penalti kolom raja terbuka.

**Manajemen waktu**
- `movetime` dipakai apa adanya (dikurangi `Move Overhead`).
- Dengan `wtime/btime`, engine menargetkan sekitar 1/30 sisa waktu ditambah 3/4 increment (atau
  memakai `movestogo` bila ada), dengan batas keras supaya tidak kehabisan waktu.
- Engine berhenti lebih awal bila hanya ada satu langkah legal atau mat sudah ditemukan.

---

## 8. Hasil pengujian

Pengujian dilakukan di Linux x86-64 (1 core):

| Pengujian | Hasil |
|---|---|
| Perft: posisi awal (d5), Kiwipete (d4), dan 4 posisi standar lainnya | Semua cocok persis dengan angka referensi |
| Mat dalam 1 dan 2 | Ditemukan dengan benar |
| Build dengan AddressSanitizer + UBSan, 2 thread | Tidak ada error |
| 2 game self-play penuh (satu sisi 2 thread, satu sisi 1 thread, kontrol waktu 3 detik + 0,1 detik) | 300 langkah tiap game, tanpa langkah ilegal atau crash |
| Konversi endgame | KQ vs K dan KR vs K berhasil mat; KBN vs K belum |
| Posisi taktik klasik (WAC), 1,5 detik per posisi | 6 dari 7 posisi terjawab benar |
| Kecepatan | sekitar 2 juta node per detik per thread pada mesin uji (satu core Xeon 2,1 GHz) |

Kecepatan di komputer Anda akan berbeda. Gunakan `bench` untuk membandingkan build.

Kekuatan bermain dalam Elo **belum diukur**. Untuk mengukurnya, adu LetterPunch dengan engine
lain yang Elo-nya diketahui lewat Cute Chess (fitur turnamen).

---

## 9. Batasan

- Tidak memakai jaringan saraf (NNUE) maupun tablebase endgame, jadi jauh di bawah engine teratas seperti Stockfish atau Leela Chess Zero.
- Belum bisa mematikan dengan KBN vs K secara andal.
- Belum didukung: Chess960, MultiPV, ponder (berpikir di waktu lawan), `searchmoves`, `go mate`, buku pembukaan.
- Tidak ada opsi pembatasan kekuatan (`UCI_Elo`), lihat saran di bagian 4.
- Deteksi pengulangan menganggap satu kali pengulangan di dalam pohon pencarian sebagai remis. Ini umum dan menguntungkan untuk pencarian, tapi bisa sedikit berbeda dari aturan tiga kali pengulangan.
- Binary yang disediakan hanya untuk Linux x86-64.

---

## 10. Pemecahan masalah

| Gejala | Penyebab dan solusi |
|---|---|
| `Permission denied` saat dijalankan | Jalankan `chmod +x <nama-file>`. |
| `Illegal instruction` | CPU terlalu lama untuk build v3. Pakai build v2, atau build sendiri dengan `make ARCH=x86-64-v2`. |
| `cannot execute binary file` | Binary ini untuk Linux x86-64. Di Windows/macOS/ARM, build dari kode sumber. |
| GUI tidak mengenali engine | Pastikan tipe engine dipilih **UCI**, dan jalankan `echo uci | ./<engine>` untuk memastikan ada `uciok`. |
| Engine sering kalah karena waktu habis | Naikkan `Move Overhead` (misalnya 100 sampai 300 ms), terutama untuk game online atau GUI yang lambat. |
| Memori terpakai terlalu banyak | Turunkan `Hash`. Ukuran hash dibulatkan ke pangkat dua, jadi cek nilai yang sebenarnya dipakai. |
| Setelah mengubah `Hash` engine terasa "membeku" sebentar | Normal. Tabel dialokasikan dan dikosongkan ulang; makin besar Hash, makin lama. |
| Hasil `bench` berbeda tiap kali | Jumlah node dengan 1 thread harus sama di tiap build. Waktunya yang bisa berbeda. Dengan banyak thread, jumlah node memang tidak deterministik. |

---

## 11. Struktur kode

Semua ada di `letterpunch.cpp`, berurutan dari atas ke bawah:

| Bagian | Isi |
|---|---|
| Tabel dan inisialisasi | Tabel serangan, Zobrist, tabel PST, tabel LMR |
| `Pos` | Struktur posisi, `put/del` bidak, parser FEN |
| `genMoves`, `makeMove`, `see` | Generator langkah, eksekusi langkah, SEE |
| `evaluate` | Fungsi evaluasi |
| Tabel transposisi | `ttProbe`, `ttStore`, `ttResize` |
| `Thread` | Pencarian (`search`, `qsearch`), iterative deepening (`run`) |
| UCI | `doPosition`, `doGo`, `main`, perintah `perft` dan `bench` |

Nama dan versi engine diatur lewat makro `ENGINE_NAME` di bagian atas file.

---

## 12. Kredit dan lisensi

- Kode engine ditulis dari nol untuk proyek ini.
- Tabel posisi bidak dan nilai material berasal dari fungsi evaluasi **PeSTO** karya Ronald Friederich (Rofchade). Kredit untuk beliau.
- Proyek ini **belum memiliki lisensi**. Pilih lisensi yang Anda inginkan (misalnya MIT atau GPL) sebelum membagikannya ke orang lain.
