#pragma once
// Private-room envelope for the existing FCEUX Qt protocol. Uses the same
// PBKDF2-SHA256 / AES-256-GCM scheme as GenX; no passphrase is sent in clear.
#include <QByteArray>
#include <QString>
#include <QTcpSocket>
#include <QtEndian>
#include <algorithm>
#include <cstring>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")
#endif

class PrivateChannel {
public:
  PrivateChannel(QTcpSocket* socket, bool host, const QString& passphrase)
    : socket(socket), secret(passphrase.toUtf8()), host(host) {
#if defined(_WIN32)
    if(secret.isEmpty()) { fail("A passphrase is required for a private room."); return; }
    if(host) {
      QByteArray salt(16, 0);
      if(BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(salt.data()), 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) { fail("Could not generate a room key."); return; }
      if(!derive(salt)) return;
      QByteArray header("FCPX\x04\0\0\0", 8);
      header.append(salt);
      socket->write(header);
    }
#else
    fail("Encrypted private rooms require this Windows build.");
#endif
  }
  ~PrivateChannel() {
#if defined(_WIN32)
    if(key) BCryptDestroyKey(key);
    if(algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
#endif
    secret.fill(0);
  }
  bool failed() const { return !error.isEmpty(); }
  QString error;
  static QString generatePassphrase() {
#if defined(_WIN32)
    unsigned char bytes[20];
    if(BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) return {};
    static const char alphabet[] = "abcdefghjkmnpqrstuvwxyz23456789";
    QString result;
    for(unsigned i = 0; i < sizeof(bytes); ++i) {
      if(i && i % 5 == 0) result += '-';
      result += QLatin1Char(alphabet[bytes[i] % (sizeof(alphabet) - 1)]);
    }
    return result;
#else
    return {};
#endif
  }
  qint64 write(const char* data, qint64 size) {
    if(failed() || size < 0 || size > MaxBytes) return -1;
    if(size == 0) return 0;
    if(!ready) {
      if(pending.size() + size > MaxBytes) { fail("Private room setup queue is too large."); return -1; }
      pending.append(data, size); return size;
    }
    QByteArray plain(data, size), sealed;
    if(!crypt(true, plain, sealed)) return -1;
    char header[4]; qToLittleEndian<quint32>(sealed.size(), header);
    if(socket->write(header, 4) != 4 || socket->write(sealed) != sealed.size()) { fail("Could not send private room data."); return -1; }
    return size;
  }
  void pump() {
    if(failed()) return;
    incoming += socket->readAll();
    if(incoming.size() > MaxBytes + 64) { fail("Private room data is too large."); return; }
    if(!ready) {
      if(incoming.size() < 24) return;
      if(incoming.left(8) != QByteArray("FCPX\x04\0\0\0", 8)) { fail("This host does not support encrypted fceuX private rooms. Both players need the updated build."); return; }
      auto salt = incoming.mid(8, 16);
      incoming.remove(0, 24);
      if(!derive(salt)) return;
      if(!pending.isEmpty()) { auto saved = pending; pending.clear(); write(saved.constData(), saved.size()); }
    }
    while(!failed() && incoming.size() >= 4) {
      quint32 size = qFromLittleEndian<quint32>(reinterpret_cast<const uchar*>(incoming.constData()));
      if(size < 17 || size > MaxBytes) { fail("Invalid private room packet."); return; }
      if(incoming.size() < size + 4) return;
      auto sealed = incoming.mid(4, size); incoming.remove(0, size + 4);
      QByteArray plain;
      if(!crypt(false, sealed, plain)) return;
      decoded += plain;
      if(decoded.size() > MaxBytes) { fail("Private room data is too large."); return; }
    }
  }
  qint64 bytesAvailable() const { return decoded.size(); }
  qint64 read(char* data, qint64 size) {
    if(size <= 0) return 0;
    auto count = std::min<qint64>(size, decoded.size());
    std::memcpy(data, decoded.constData(), count); decoded.remove(0, count); return count;
  }
private:
  static constexpr int MaxBytes = 8 * 1024 * 1024;
  QTcpSocket* socket;
  QByteArray secret, incoming, decoded, pending;
  bool host, ready = false;
  quint64 sent = 0, received = 0;
#if defined(_WIN32)
  BCRYPT_ALG_HANDLE algorithm = nullptr;
  BCRYPT_KEY_HANDLE key = nullptr;
#endif
  void fail(const QString& reason) { error = reason; socket->disconnectFromHost(); }
  bool derive(const QByteArray& salt) {
#if defined(_WIN32)
    BCRYPT_ALG_HANDLE sha = nullptr;
    unsigned char derived[32] = {};
    bool ok = BCryptOpenAlgorithmProvider(&sha, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0;
    if(ok) ok = BCryptDeriveKeyPBKDF2(sha, reinterpret_cast<PUCHAR>(secret.data()), secret.size(), reinterpret_cast<PUCHAR>(const_cast<char*>(salt.constData())), salt.size(), 100000, derived, sizeof(derived), 0) == 0;
    if(sha) BCryptCloseAlgorithmProvider(sha, 0);
    if(ok) ok = BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_AES_ALGORITHM, nullptr, 0) == 0;
    if(ok) ok = BCryptSetProperty(algorithm, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)), sizeof(BCRYPT_CHAIN_MODE_GCM), 0) == 0;
    if(ok) ok = BCryptGenerateSymmetricKey(algorithm, &key, nullptr, 0, derived, sizeof(derived), 0) == 0;
    SecureZeroMemory(derived, sizeof(derived)); secret.fill(0); secret.clear();
    if(!ok) { fail("Could not set up private room encryption."); return false; }
    ready = true; return true;
#else
    return false;
#endif
  }
  bool crypt(bool encrypt, const QByteArray& data, QByteArray& output) {
#if defined(_WIN32)
    unsigned char nonce[12] = {};
    nonce[0] = encrypt ? (host ? 0 : 1) : (host ? 1 : 0);
    qToLittleEndian<quint64>(encrypt ? sent++ : received++, nonce + 4);
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info; BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = nonce; info.cbNonce = sizeof(nonce);
    unsigned char tag[16] = {};
    auto bytes = data.size() - (encrypt ? 0 : 16);
    if(bytes < 0) { fail("Invalid private room data."); return false; }
    info.pbTag = encrypt ? tag : reinterpret_cast<PUCHAR>(const_cast<char*>(data.constData()) + bytes);
    info.cbTag = sizeof(tag);
    output.resize(bytes + (encrypt ? 16 : 0));
    ULONG written = 0;
    auto function = encrypt ? BCryptEncrypt : BCryptDecrypt;
    auto result = function(key, reinterpret_cast<PUCHAR>(const_cast<char*>(data.constData())), bytes, &info, nullptr, 0, reinterpret_cast<PUCHAR>(output.data()), bytes, &written, 0);
    if(result != 0) { fail("Wrong passphrase or invalid encrypted room data."); return false; }
    if(encrypt) std::memcpy(output.data() + bytes, tag, sizeof(tag));
    return true;
#else
    return false;
#endif
  }
};
