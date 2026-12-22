// encoding: UTF-8
#ifndef __CRYPTO_H__
#define __CRYPTO_H__

#include "../TargetVersion.h"
#include <windows.h>
#include <stdbool.h>
#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)
#define BUG1(a, b)   \
    {                \
        perror("a"); \
    }
#define BUG(a) { perror("a"); }
#else
#define BUG1(a,b) ((void)0);
#define BUG(a) ((void)0);
#endif

#define PREAMBLE_SIZE 8			  // 4 byte signature + 4 byte subfile type
#define PAD_SLOP 16           // padding for block chain
#define KEY_BYTES 32			    // 32 bytes = 256 bits of key
#define PREAMBLE 0x01020304		// first 4 bytes of the file
#define FILEKEY_FORMAT 1		  // next 4 bytes determine version/format
#define MASTERKEY_FORMAT 2		// format with master key
#define MASTER_KEY_OFFSET (PREAMBLE_SIZE+AES_MAX_IV_SIZE)

#define DECRYPT_SUCCESS 0x00
#define DECRYPT_WRONG_PASS 0x02
#define DECRYPT_NO_ENCRYPTION 0x04
#define DECRYPT_CANCELED_NO_PASS 0x08
#define DECRYPT_FATAL_ERROR 0x10

bool IsEncryptionRequired();

#ifdef __cplusplus
#include "../Helpers.h"
// Asks for the passphrase of an encrypted file image and replaces the image with its text; any other data, or an
// image without the right passphrase, stays as it is. Returns DECRYPT_ flags.
int DecryptBuffer(HWND hwnd, HeapMemPtr<char[]>& data, size_t* size);
// Encrypts data into a file image: preamble, IVs and padded cipher text.
bool EncryptToBuffer(BYTE* data, size_t size, HeapMemPtr<char[]>& output, size_t* outputSize);
#endif

bool GetFileKey(HWND hwnd);
void ResetEncryption();

#ifdef __cplusplus
#include <memory>
struct EncryptionKeys; // the passphrases and keys of the document
std::shared_ptr<const EncryptionKeys> CopyEncryptionKeys();
void RestoreEncryptionKeys(const EncryptionKeys& keys);
#endif

#endif
