# 🚀 PackFS: Signed Read-Only Packs + FUSE + Full-Text Search

Go Version Docker License: MIT PRs Welcome

A production-ready, read-only content pack system with a FUSE filesystem (`packfs`), a builder/CLI (`packctl`), an indexer daemon (`indexd`) with SQLite FTS5, and a query CLI (`packgrep`). Build reproducible `.pack` images, verify signatures, mount as a filesystem, index multiple mounts, and search instantly.

## ✨ Features
- 🔐 **Signed Packs**: Ed25519 signatures (OpenSSL) over the manifest; `packfs` can enforce validity
- 🚀 **Fast Access**: Memory-efficient blob table + direct `pread` reads; optional zstd frames
- 📦 **Pack Builder**: `packctl build` produces deterministic `.pack` files with manifest
- ✅ **Strict Verification**: `packctl verify` validates hashes and signatures
- 📚 **FUSE Mount**: `packfs` exposes pack contents with `.packfs/info.json` metadata
- 🔍 **Global Search**: `indexd` builds a single SQLite FTS5 index over one or many mounts
- 🧰 **CLI Search**: `packgrep` executes ranked full-text queries
- 🐧 **Linux/macOS**: FUSE3 (Linux) and macFUSE (macOS)
- 🧪 **CI-Ready**: GitHub Actions build and smoke tests

## 🧱 Pack Format (Random-Access Friendly)
- Header (16B): ascii `"PACKFS1\0"` + `u64 manifest_size` (LE)
- `manifest.json` (exactly `manifest_size` bytes)
- Blob table (binary entries): `[32B blake3][u64 offset][u64 size][u8 zstd_flag]`
- Payloads (concatenated). If `zstd_flag=1` → zstd frame; else raw bytes
- Signature trailer (optional): `[u32 0x5349474E]['SIG1'][u32 pk_len][pk][u32 sig_len][sig]`
  - Signature is Ed25519 over the manifest bytes only

Manifest schema (excerpt):
```json
{
  "pack_id": "<blake3 of concat of file hashes>",
  "created_at": "<iso8601>",
  "files": [
    {"path":"/docs/a.txt","mime":"text/plain","size":12,"blake3":"<hex>","blob_index":0}
  ]
}
```

## 📦 Quick Start

### 1) Install prerequisites (Linux)
```bash
sudo apt-get update -y
sudo apt-get install -y cmake build-essential pkg-config libfuse3-dev \
  libzstd-dev libssl-dev libsqlite3-dev
```
macOS: install Xcode tools + macFUSE; ensure headers available; large-file support is enabled by toolchain.

### 2) Build all
```bash
./scripts/build.sh
```

### 3) Create a signed pack
```bash
mkdir -p ./keys ./dist
openssl genpkey -algorithm Ed25519 -out ./keys/ed25519.pem
./build/packctl/packctl build --in ./samples/docs --out ./dist/wiki.pack --sign ./keys/ed25519.pem
```

### 4) Verify
```bash
./build/packctl/packctl verify --file ./dist/wiki.pack
# prints: pack_id, signature status (valid/invalid/absent), file count, total bytes
```

### 5) Mount
```bash
sudo ./build/packctl/packctl mount --file ./dist/wiki.pack --target /mnt/wiki
ls -R /mnt/wiki
cat /mnt/wiki/docs/a.txt
cat /mnt/wiki/.packfs/info.json
```
Notes:
- `packfs` enforces signatures by default. To allow unsigned packs: pass `--require-signed 0` (WARNING will be printed).

### 6) Index and Search
```bash
./build/indexd/indexd --scan /mnt/wiki --db ~/.packfs/index.db --listen 127.0.0.1:8765 --reindex &
curl 'http://127.0.0.1:8765/stats'
curl 'http://127.0.0.1:8765/search?q=hello&k=5'
./build/packgrep/packgrep "hello" --top 5 --db ~/.packfs/index.db
```
Incremental: after content changes → rebuild pack → remount → run `indexd` without `--reindex`.

## 🏗️ Architecture
```
Source Files → packctl build → .pack
                                 │
                                 ▼
                           packfs (FUSE) → read-only FS
                                 │
                                 ▼
                         indexd (FTS5) ← scan /mnt/*
                                 │
                                 ├── HTTP: /search, /stats
                                 ▼
                           packgrep (CLI)
```

## 🔧 Commands
- Build unsigned:
  ```bash
  ./build/packctl/packctl build --in ./samples/docs --out ./dist/wiki.pack
  ```
- Build signed:
  ```bash
  ./build/packctl/packctl build --in ./samples/docs --out ./dist/wiki.pack --sign ./keys/ed25519.pem
  ```
- Verify:
  ```bash
  ./build/packctl/packctl verify --file ./dist/wiki.pack
  ```
- Mount (FUSE):
  ```bash
  sudo ./build/packctl/packctl mount --file ./dist/wiki.pack --target /mnt/wiki
  ```
- Index (HTTP on 127.0.0.1:8765):
  ```bash
  ./build/indexd/indexd --scan /mnt/wiki --db ~/.packfs/index.db --listen 127.0.0.1:8765 --reindex
  ```
- Query (CLI):
  ```bash
  ./build/packgrep/packgrep "query" --top 10 --db ~/.packfs/index.db
  ```

## ⚙️ Configuration & Behavior
- zstd: files > 8 KiB are compressed to a full zstd frame (level 10) during build
- `packfs` reads raw payloads directly; `.packfs/info.json` summarizes mounted pack
- `indexd` stores docs and an FTS5 virtual table; `.html` stripped via regex for MVP

## 🧪 Acceptance
1. Build succeeds: `./scripts/build.sh`
2. `packctl build --in ./samples/docs --out ./dist/wiki.pack` produces a pack
3. `packctl verify --file ./dist/wiki.pack` prints OK with `pack_id`
4. `sudo packctl mount --file ./dist/wiki.pack --target /mnt/wiki` mounts
5. `ls -R /mnt/wiki` shows `a.txt`, `b.md`, `guide.html`
6. `cat /mnt/wiki/docs/a.txt` matches source
7. `indexd --scan /mnt/wiki --db ~/.packfs/index.db --listen 127.0.0.1:8765 --reindex` serves queries
8. `curl 'http://127.0.0.1:8765/search?q=memory&k=5'` returns JSON; `packgrep` prints matches

## 🐳 Containers (Optional)
A Docker setup is not included yet; contributions welcome to add a `docker-compose.yml` with `packfs` (privileged FUSE), `indexd`, and a small dashboard.

## 🧰 Development
```bash
./scripts/build.sh
./build/packctl/packctl build --in samples/docs --out dist/wiki.pack --sign keys/ed25519.pem
./build/packctl/packctl verify --file dist/wiki.pack
sudo ./build/packctl/packctl mount --file dist/wiki.pack --target /mnt/wiki
./build/indexd/indexd --scan /mnt/wiki --db ~/.packfs/index.db --listen 127.0.0.1:8765 --reindex
```

## 🧩 Systemd (Optional)
`packfs/systemd/` provides:
- `packfs@.service` – template mount unit (uses an env file)
- `indexd.service` – indexer depending on a mount
- `wiki.env` – example env file

Setup:
```bash
mkdir -p ~/.config/systemd/user ~/.config/packfs
cp -r packfs/systemd/* ~/.config/systemd/user/
cp packfs/systemd/wiki.env ~/.config/packfs/wiki.env
systemctl --user daemon-reload
systemctl --user enable --now packfs@wiki.service indexd.service
```

## 🐧 WSL Notes
- FUSE support may be limited; prefer native Linux if mounting fails
- You can still build and index the source directory directly

## 🩺 Troubleshooting
- FUSE permissions: add your user to `fuse` group; set `user_allow_other` in `/etc/fuse.conf`
- Dependencies missing: `libfuse3-dev libssl-dev libzstd-dev libsqlite3-dev`
- HTTP not responding: check `/tmp/indexd.log`
- Mount issues: run `packfs` in foreground or review `/tmp/packfs.log`

## 🤝 Contributing
- Fork → Feature branch → Changes → Tests (where applicable) → PR
- See `CONTRIBUTING.md`

## 🔐 Security
- Ed25519 signatures via OpenSSL over manifest
- Default `packfs` policy requires a valid signature
- Replace bundled BLAKE3 placeholder with official C impl for production
- See `SECURITY.md`

## 📜 License
MIT — see `LICENSE`
