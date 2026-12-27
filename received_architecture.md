# Bifrost — P2P File Transfer CLI

## Goal
A fast, cross-platform, portfolio-grade P2P file transfer CLI tool inspired by `croc`.
Two users transfer files directly Peer-to-Peer using a 4-word human-readable code. The 5-minute TTL applies only while waiting for the peer to join the room — once connected directly over UDP, the transfer has no time limit.

## How It Works (Big Picture)
1. **Split & Send:** Cut the file into small 1200-byte chunks and send them over UDP.
2. **Reliability:** Give every chunk a sequence number so the receiver can send ACKs and request missing chunks (later sped up with a simple fixed sliding window).
3. **Encryption:** Agree on session keys with `libsodium` and encrypt every packet before it hits the network.
4. **Finding Each Other (Last Phase):** Exchange public `IP:port` addresses via a tiny Cloudflare Worker room (`RoomID = BLAKE2b(words)`) using STUN + UDP Hole Punching, then send file data directly P2P.

## Tech Stack (100% Free Tier)
- **Language:** Modern C++20 (all code, comments, and CLI messages in English)
- **Build & Packages:** CMake + vcpkg (Windows MSVC / cross-platform)
- **CLI Parsing:** CLI11
- **Networking:** Standalone Asio (UDP) + IXWebSocket (TLS `wss://` signaling)
- **Cryptography:** libsodium (`crypto_kx` X25519 key exchange for MVP, `XChaCha20-Poly1305` AEAD encryption, streaming `BLAKE2b`, `randombytes_uniform`)
- **Signaling Server:** Cloudflare Workers + Durable Objects (WebSocket Hibernation API + 5-min Alarm TTL) — exchanges only IP/port metadata, never touches file data or raw 4-word code (`RoomID = BLAKE2b(words)`).
- **NAT Traversal:** Simple custom STUN client (RFC 5389, `stun.l.google.com:19302`) + UDP Hole Punching.

## Simple Module Layout (Grows Gradually)
Only create a file when you reach its stage — start small and keep it simple:
```text
src/
├── main.cpp              # CLI11 + interactive menu
├── net/
│   └── udp_socket.*      # Thin Asio UDP wrapper (later: stun.*, signaling.*)
├── protocol/
│   └── packet.*          # Packet header (type, seq, length) + 1200 B payload
├── transfer/
│   └── transfer.*        # sendFile / receiveFile + safe file writing (.bifrost.part)
└── crypto/
    └── crypto.*          # 4-word code, BLAKE2b, crypto_kx + XChaCha20-Poly1305
worker/                   # Cloudflare Workers + Durable Objects (added in Phase 5)
```

## Key Design Decisions (Simple & Practical)
- **1200-byte payload:** Leaves room for our packet header + 16 B Poly1305 auth tag + IP/UDP headers so packets fit safely inside 1280 B MTU without IP fragmentation.
- **Large-file friendly (`uint64_t` + streaming):** Never load whole files into RAM; read/write sequentially in chunks, compute `BLAKE2b` incrementally (`init/update/final`), and enlarge OS UDP buffers (`SO_RCVBUF`/`SO_SNDBUF`) when moving to fast transfer.
- **UX:** Double-click (`argc == 1`) opens interactive menu (saves to `Downloads`); CLI mode (`bifrost send <file>`, `bifrost receive [code]`) works in current directory with optional `-o/--out`.
- **Filesystem safety:** Always strip paths with `fs::path(name).filename()`, write to `.bifrost.part` until checksum passes, and never silently overwrite existing files.

## Roadmap & Current Status (MVP First!)

### Phase 1: Local UDP (`127.0.0.1`)
- [x] **Stage 1:** CMake + vcpkg + CLI11 skeleton + interactive mode (`src/main.cpp`)
- [x] **Stage 2A:** "Hello UDP" — send/receive one text message on `127.0.0.1:9000` using `UDPSocket`
- [x] **Stage 2B:** Raw file transfer on `127.0.0.1` — split a file into 1200 B chunks, send filename + bytes, save on the receiver side (with `fs::path::filename()`)

### Phase 2: Reliable & Fast Transfer
- [ ] **Stage 3A:** Simple binary packet header (`META`, `DATA`, `ACK`, `FIN`, chunk number, length) using `std::span` with length checks
- [ ] **Stage 3B:** Basic reliability (Stop-and-Wait) — send 1 packet, wait for `ACK` with timeout, retransmit if lost
- [ ] **Stage 3C:** Fast transfer — upgrade to a **fixed Sliding Window** (e.g. 32–64 packets in flight) + selective retransmit + larger OS socket buffers (`SO_RCVBUF`/`SO_SNDBUF`)
- [ ] **Stage 3D:** Integrity & safe saving — add `libsodium`, streaming `BLAKE2b` checksum, `.bifrost.part` temporary file, no silent overwrite, `-o/--out` & `Downloads` folder

### Phase 3: Encryption & 4-Word Code
- [ ] **Stage 4A:** 4-word EFF code generator (`randombytes_uniform`) & `RoomID = BLAKE2b(words)`
- [ ] **Stage 4B:** Session key exchange with built-in `libsodium` `crypto_kx` (bound to the 4-word code) + `XChaCha20-Poly1305` packet encryption (unique monotonic nonce + `sodium_memzero()`)

### Phase 4: Console Polish
- [ ] **Stage 5:** Progress bar (MB/s, %, ETA), console colors, 5-minute room TTL timer, and Windows drag-and-drop quote stripping

### Phase 5: Real Internet P2P
- [ ] **Stage 6A:** Cloudflare Workers + Durable Objects signaling server (`worker/`) + `IXWebSocket` (`wss://`) client in C++
- [ ] **Stage 6B:** Simple STUN client (RFC 5389) + UDP Hole Punching + real cross-network test (clean error message on Symmetric NAT timeout + privacy note in `README.md`)

### Phase 6: Optional v2 Upgrades *(after MVP works end-to-end!)*
- [ ] **Upgrade A (Crypto):** Replace `crypto_kx` handshake with custom **SPAKE2 over Ristretto255** verified against RFC 9382 test vectors
- [ ] **Upgrade B (Speed):** Upgrade fixed sliding window to adaptive **AIMD** congestion control
- [ ] **Upgrade C (Tests):** Add **Catch2** unit tests for protocol framing, window logic, and crypto
- [ ] **Upgrade D (NAT):** Add TURN / `libjuice` fallback for Symmetric NAT networks

## Security Checklist
- [ ] **Zero-Knowledge Signaling:** Never send the raw 4-word code to Cloudflare Workers; send only `RoomID = BLAKE2b(words)`.
- [ ] **Key Exchange & Forward Secrecy:** Derive fresh per-session keys using `libsodium` `crypto_kx` bound to the 4-word code (upgradeable to SPAKE2 in v2).
- [ ] **Authenticated Encryption (AEAD):** Encrypt every UDP packet with `libsodium` (`XChaCha20-Poly1305`) and reject any packet that fails authentication.
- [ ] **Unique Nonces:** Never reuse a nonce under the same session key (derive from strictly increasing `packet_id` + direction bit).
- [ ] **Memory Safety (C++20):** Treat all incoming UDP packets as untrusted; validate packet lengths before parsing (`std::span`) and wipe secrets with `sodium_memzero()`.
- [ ] **Filesystem Safety:** Strip directory components (`fs::path(name).filename()`); write to `.bifrost.part` until BLAKE2b passes; never silently overwrite existing files.
- [ ] **Privacy Note (P2P Trade-off):** Direct P2P requires peers to exchange public IP addresses for UDP Hole Punching — document this clearly in `README.md`.

## Learning Guidelines for AI Assistant (Strict Mentor Mode)
- **No Full Implementations or Autonomous Edits:** NEVER write complete functions, classes, or full file implementations, and NEVER directly edit or overwrite source files in `src/` unless I explicitly say *"write the full code for this"*.
- **Break Down, Don't Solve:** When I start a new task or stage, break it into small, concrete sub-tasks, name the relevant C++20 / Asio / libsodium APIs or concepts, and let me write the first attempt myself.
- **Hints Over Copy-Paste:** If I get stuck, give me a conceptual hint or at most a tiny (2–5 line) generic syntax example — never a drop-in solution tailored to my exact variables.
- **Code Review First:** When I show you my code or a compiler error, explain *what* is wrong and *why* it happens, point me to the right concept or line, and let me apply the fix myself.
- **Verify Understanding:** Before moving to the next stage, ask me 1–2 short questions about the code I just wrote (e.g., edge cases, memory safety, or protocol behavior) to make sure I actually understand it.
- **Small, Testable Commits:** Remind me to test and commit after each working milestone.