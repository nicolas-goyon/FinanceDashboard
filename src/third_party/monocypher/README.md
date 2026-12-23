# Monocypher 4.0.3

The encryption of the sync file (`src/sync/SyncFile.cpp`): Argon2id and XChaCha20-Poly1305.
Qt has no public cipher.

- Site: https://monocypher.org
- Licence: BSD-2-Clause or CC0-1.0 (`LICENSE.txt`)
- Source: `monocypher.c` and `monocypher.h`, not changed, from the source package of
  `pymonocypher` 4.0.3.7 on PyPI (SHA-256
  `1b549569ca5e36f26cb4e0281bf8ce8eb91a9ebb8d865b38fd8a856ecb47dfbc`)

`tests/sync_test.cpp` checks it against values from two other libraries (argon2-cffi and
libsodium).
