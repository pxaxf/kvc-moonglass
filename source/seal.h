// Encryption for the transfer to a phone: ChaCha20-Poly1305 (RFC 8439).
// The 3DS seals; the same code, as WebAssembly, opens it in the phone's browser.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SEAL_KEY   32
#define SEAL_TAG   16
#define SEAL_BLOCK 32768                   // the file is sealed in pieces of this size

enum { SEAL_INFO = 1, SEAL_FILE = 2 };     // what a piece belongs to; with its number, never used twice

// Encrypts n bytes in place and writes the tag behind them.
void seal(const uint8_t key[SEAL_KEY], uint32_t kind, uint32_t number, uint8_t *data, size_t n);
// n without the tag. False, and the data stays encrypted, if anything was changed on the way.
bool unseal(const uint8_t key[SEAL_KEY], uint32_t kind, uint32_t number, uint8_t *data, size_t n);
