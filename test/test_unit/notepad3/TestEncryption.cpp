#include "AppFakes.h"
#include "crypto/crypto.h"
extern "C" {
#include "crypto/rijndael-api-fst.h"
}
#include <catch_amalgamated.hpp>
#include <cstring>
#include <string>

TEST_CASE("An encrypted file image holds the preamble, the IV and text that decrypts to the original", "[notepad3][encryption]")
{
    size_t const size = GENERATE(as<size_t>{}, 1, 15, 16, 17, 32, 33, 1000);
    std::string text;
    for (size_t i = 0; i < size; ++i) { text += static_cast<char>(i * 7); }
    std::string const original = text;
    ResetEncryption(); // without a passphrase the key is all zeros
    HeapMemPtr<char[]> image;
    size_t imageSize = 0;
    REQUIRE(EncryptToBuffer(reinterpret_cast<BYTE*>(text.data()), size, image, &imageSize));
    CHECK(text == original);

    size_t const offset = PREAMBLE_SIZE + AES_MAX_IV_SIZE;
    REQUIRE(imageSize > offset);
    CHECK((imageSize - offset) % 16 == 0);
    CHECK(imageSize - offset > size);
    long header[2] = {};
    std::memcpy(header, image.get(), sizeof(header));
    CHECK(header[0] == PREAMBLE);
    CHECK(header[1] == FILEKEY_FORMAT);

    BYTE key[KEY_BYTES] = {};
    AES_keyInstance decode;
    AES_cipherInstance cipher;
    auto* const bytes = reinterpret_cast<BYTE*>(image.get());
    AES_bin_setup(&decode, AES_DIR_DECRYPT, KEY_BYTES * 8, key);
    AES_bin_cipherInit(&cipher, AES_MODE_CBC, bytes + PREAMBLE_SIZE);
    std::string plain(imageSize, '\0');
    ptrdiff_t const decrypted = AES_padDecrypt(&cipher, &decode, bytes + offset, static_cast<ptrdiff_t>(imageSize - offset),
                                               reinterpret_cast<BYTE*>(plain.data()));
    REQUIRE(decrypted == static_cast<ptrdiff_t>(size));
    plain.resize(size);
    CHECK(plain == original);
}
