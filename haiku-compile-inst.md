# Instruksi compile manual di Haiku

Dokumen ini menjelaskan cara membangun Blanket langsung di Haiku/Renku OS
memakai Makefile yang sama dengan port Hokku/Cosmoe.

**Status:** target rilis port ini adalah **Hokku/Cosmoe x86_64**. Build native
Haiku **belum diuji** sebagai bagian dari rilis; instruksi ini diberikan sebagai
referensi dan titik awal jika port native Haiku ingin dicoba.

## Prasyarat

Install compiler, make, header Haiku dan tool resource:

```sh
pkgman install gcc make haiku_devel git
```

Paket `haiku_devel` menyediakan `rc`, `xres`, `mimeset`, header
`private/interface/AboutWindow.h` dan pustaka `liblocalestub`.

## Siapkan source

Gunakan source tree dari branch `hokku` (bukan `master` upstream GTK). Pastikan
file-file ini ada:

- `Makefile`
- `Blanket.rdef`
- `src/`
- `data/resources/sounds/*.ogg` (14 file Ogg Vorbis yang disematkan)

Contoh:

```sh
cd /path/ke/blanket
ls Makefile Blanket.rdef src data/resources/sounds
```

## Build

Pada Haiku, Makefile akan mendeteksi `uname -s = Haiku` dan memakai cabang
Haiku: `-lbe -ltracker -ltranslation -lnetwork -llocalestub`, serta
mengompile resource dengan `rc` dan memasangnya ke binary dengan `xres`.

```sh
make clean    # opsional, untuk build bersih
make
make test
```

`make test` hanya menguji `src/core/` dan tidak memerlukan Haiku API, jadi
harus lulus juga di host lain.

Hasil build:

- binary: `./Blanket`
- resource mentah: `obj/Blanket.rsrc`
- resource sudah tertanam di binary oleh `xres`

## Verifikasi cepat

```sh
catattr BEOS:APP_SIG Blanket
```

Harus menampilkan:

```text
application/x-vnd.idumych.Blanket
```

Jalankan dari Terminal atau Tracker:

```sh
./Blanket
```

Keluar dengan **Alt+Q** (pada Haiku, `B_COMMAND_KEY` adalah Alt; pada Linux
Hokku/Cosmoe adalah Ctrl+Q).

## Install

```sh
make install
```

Makefile menyalin binary ke:

```sh
$(finddir B_USER_NONPACKAGED_DIRECTORY)/apps/Blanket
```

dan menjalankan `mimeset -f` bila tersedia. Setelah itu Blanket bisa dijalankan
dari Deskbar/Tracker seperti aplikasi Haiku lainnya.

## Settings dan data

File pengaturan disimpan di:

```text
~/config/settings/Blanket/settings
```

File suara kustom dibaca dari path yang dipilih lewat menu **Add sound…**.
Format yang diuji adalah Ogg Vorbis.

## Yang belum di-port

Sama seperti build Hokku/Cosmoe:

- tidak ada MPRIS/D-Bus atau desktop portal;
- “Keep playing when closed” dan “Inhibit suspension while playing” hanya
  disimpan di settings, belum diimplementasikan;
- menutup jendela menghentikan aplikasi.

## Troubleshooting

| Gejala | Penyebab | Perbaikan |
|---|---|---|
| `rc: command not found` atau `xres: command not found` | `haiku_devel` belum terpasang | `pkgman install haiku_devel` |
| `fatal error: private/interface/AboutWindow.h: No such file` | header privat belum ada | pasang `haiku_devel`; cabang non-COSMOE memakai header privat Haiku |
| `cannot find -llocalestub` | pustaka lokal belum ada | pasang `haiku_devel` |
| `rc` gagal membaca `.ogg` | `data/resources/sounds/` tidak lengkap | salin 14 file `.ogg` dari source upstream |
| binary tidak punya `BEOS:APP_SIG` | `xres` tidak dijalankan | hapus `obj/` lalu ulangi `make` |

## hubungan dengan build Linux

`Makefile` yang sama juga dipakai oleh `packaging/appimage/build-appimage.sh`
untuk Hokku/Cosmoe dengan `COSMOE_ROOT=<stage>/usr` dan `-DAPP_COSMOE`.
Perbedaan Haiku vs Cosmoe dijaga lewat define tersebut dan cabang Makefile,
bukan dengan source tree terpisah.
