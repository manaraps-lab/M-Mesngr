// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/lmccategories.h"
#include "crypto.h"
#include <QFile>
#include <QDir>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QHash>
#include <QSet>

// The RSA envelope on the wire is PKCS#1 PEM ("RSA PUBLIC KEY") by design:
// released peers parse it with a PKCS#1-only reader, so generateRSA keeps
// emitting those exact bytes. All key handling underneath is OpenSSL 3.0
// native (EVP_PKEY + OSSL_ENCODER/OSSL_DECODER); no deprecated RSA_* calls.

lmcCrypto::lmcCrypto(void) {
  pKey = NULL;
  encryptMap.clear();
  decryptMap.clear();
  bits = 2048;
  exponent = 65537;
}

lmcCrypto::~lmcCrypto(void) {
  EVP_PKEY_free(pKey);
}

//	creates an RSA key pair and returns the string representation of the public key.
//	The public key stays PKCS#1 PEM ("RSA PUBLIC KEY"): released peers parse
//	the wire format with a PKCS#1-only reader, so the bytes must not change
//	even though key generation is EVP_PKEY now.
QByteArray lmcCrypto::generateRSA(const QString& keyFile) {
  EVP_PKEY* key = NULL;
  bool loaded = false;

  //	A saved identity key keeps this device's fingerprint stable across restarts.
  if(!keyFile.isEmpty()) {
    QFile f(keyFile);
    if(f.open(QIODevice::ReadOnly)) {
      QByteArray pem = f.readAll();
      f.close();
      BIO* rbio = BIO_new_mem_buf(pem.constData(), pem.size());
      OSSL_DECODER_CTX* dctx =
        OSSL_DECODER_CTX_new_for_pkey(&key, "PEM", NULL, "RSA", OSSL_KEYMGMT_SELECT_KEYPAIR, NULL, NULL);
      if(rbio != NULL && dctx != NULL && OSSL_DECODER_from_bio(dctx, rbio) == 1 && key != NULL)
        loaded = true;
      else if(key != NULL) {
        EVP_PKEY_free(key);
        key = NULL;
      }
      OSSL_DECODER_CTX_free(dctx);
      BIO_free_all(rbio);
    }
  }

  if(!loaded) {
    EVP_PKEY_CTX* kctx = EVP_PKEY_CTX_new_from_name(NULL, "RSA", NULL);
    BIGNUM* bn = BN_new();
    if(kctx == NULL || bn == NULL || BN_set_word(bn, exponent) != 1 ||
       EVP_PKEY_keygen_init(kctx) != 1 || EVP_PKEY_CTX_set_rsa_keygen_bits(kctx, bits) != 1 ||
       EVP_PKEY_CTX_set1_rsa_keygen_pubexp(kctx, bn) != 1 || EVP_PKEY_generate(kctx, &key) != 1) {
      qCCritical(lmcCoreLog(), "RSA key generation failed");
      BN_free(bn);
      EVP_PKEY_CTX_free(kctx);
      return QByteArray();
    }
    BN_free(bn);
    EVP_PKEY_CTX_free(kctx);

    if(!keyFile.isEmpty()) {
      BIO* wbio = BIO_new(BIO_s_mem());
      OSSL_ENCODER_CTX* wctx =
        OSSL_ENCODER_CTX_new_for_pkey(key, OSSL_KEYMGMT_SELECT_KEYPAIR, "PEM", "PrivateKeyInfo", NULL);
      if(wbio != NULL && wctx != NULL && OSSL_ENCODER_to_bio(wctx, wbio) == 1) {
        char* pem = NULL;
        const long len = BIO_get_mem_data(wbio, &pem);
        QFile out(keyFile);
        QDir().mkpath(QFileInfo(keyFile).absolutePath());
        if(out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
          out.write(pem, len);
          out.close();
          out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
        }
      }
      OSSL_ENCODER_CTX_free(wctx);
      BIO_free_all(wbio);
    }
  }

  BIO* bio = BIO_new(BIO_s_mem());
  OSSL_ENCODER_CTX* ectx =
    OSSL_ENCODER_CTX_new_for_pkey(key, OSSL_KEYMGMT_SELECT_PUBLIC_KEY, "PEM", "pkcs1", NULL);
  if(bio == NULL || ectx == NULL || OSSL_ENCODER_to_bio(ectx, bio) != 1) {
    qCCritical(lmcCoreLog(), "Public key export failed");
    OSSL_ENCODER_CTX_free(ectx);
    BIO_free_all(bio);
    EVP_PKEY_free(key);
    return QByteArray();
  }
  OSSL_ENCODER_CTX_free(ectx);
  char* pemKey = NULL;
  const long keylen = BIO_get_mem_data(bio, &pemKey);
  publicKey = QByteArray(pemKey, keylen);
  BIO_free_all(bio);

  EVP_PKEY_free(pKey);
  pKey = key;
  return publicKey;
}

//	generates a random aes key and iv, and encrypts it with the public key.
//	Accepts PKCS#1 ("RSA PUBLIC KEY", what generateRSA emits and released
//	peers send) as well as SubjectPublicKeyInfo ("PUBLIC KEY", liberal read).
//	The sealed envelope stays RSA-OAEP-SHA1 so released peers can open it.
void lmcCrypto::setTrustFile(const QString& path) {
  trustFile = path;
  knownPeers.clear();
  QFile f(path);
  if(!f.open(QIODevice::ReadOnly | QIODevice::Text))
    return;
  while(!f.atEnd()) {
    const QString line = QString::fromUtf8(f.readLine()).trimmed();
    const int eq = line.indexOf(QLatin1Char('='));
    if(eq > 0)
      knownPeers.insert(line.left(eq), line.mid(eq + 1));
  }
}

void lmcCrypto::notePeerKey(const QString& userId, const QByteArray& pubKey) {
  peerKeys.insert(userId, pubKey);
  if(trustFile.isEmpty() || userId.isEmpty())
    return;
  const QString fp = QString::fromLatin1(QCryptographicHash::hash(pubKey, QCryptographicHash::Sha256).toHex());
  const QString old = knownPeers.value(userId);
  if(old == fp)
    return;
  if(!old.isEmpty()) {
    changedPeers.insert(userId);
    qCWarning(lmcCoreLog(), "Key fingerprint of peer %s changed since it was first seen", qPrintable(userId));
  }
  knownPeers.insert(userId, fp);
  QDir().mkpath(QFileInfo(trustFile).absolutePath());
  QFile f(trustFile);
  if(f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
    for(auto it = knownPeers.constBegin(); it != knownPeers.constEnd(); ++it)
      f.write((it.key() + QLatin1Char('=') + it.value() + QLatin1Char('\n')).toUtf8());
  }
}

QByteArray lmcCrypto::generateAES(QString* lpszUserId, QByteArray& pubKey) {
  notePeerKey(*lpszUserId, pubKey);
  EVP_PKEY* peerKey = NULL;
  OSSL_DECODER_CTX* dctx = OSSL_DECODER_CTX_new_for_pkey(
    &peerKey, "PEM", NULL, "RSA", OSSL_KEYMGMT_SELECT_PUBLIC_KEY, NULL, NULL);
  BIO* bio = BIO_new_mem_buf(pubKey.data(), pubKey.length());
  if(dctx == NULL || bio == NULL || OSSL_DECODER_from_bio(dctx, bio) != 1 || peerKey == NULL) {
    qCCritical(lmcCoreLog(), "Public key parse failed");
    OSSL_DECODER_CTX_free(dctx);
    BIO_free_all(bio);
    return QByteArray();
  }
  OSSL_DECODER_CTX_free(dctx);
  BIO_free_all(bio);

  int keyDataLen = 32;
  unsigned char* keyData = (unsigned char*)malloc(keyDataLen);
  if(keyData == NULL || RAND_bytes(keyData, keyDataLen) != 1) {
    qCCritical(lmcCoreLog(), "Session nonce failed");
    free(keyData);
    EVP_PKEY_free(peerKey);
    return QByteArray();
  }
  int keyLen = 32;
  int ivLen = EVP_CIPHER_iv_length(EVP_aes_256_cbc());
  int keyIvLen = keyLen + ivLen;
  unsigned char* keyIv = (unsigned char*)malloc(keyIvLen);
  if(keyIv == NULL) {
    qCCritical(lmcCoreLog(), "Session buffer failed");
    free(keyData);
    EVP_PKEY_free(peerKey);
    return QByteArray();
  }
  int rounds = 5;
  keyLen = EVP_BytesToKey(EVP_aes_256_cbc(), EVP_sha1(), NULL, keyData, keyDataLen, rounds, keyIv, keyIv + keyLen);

  EVP_PKEY_CTX* wctx = EVP_PKEY_CTX_new(peerKey, NULL);
  size_t eKeyIvLen = 0;
  if(wctx == NULL || EVP_PKEY_encrypt_init(wctx) != 1 ||
     EVP_PKEY_CTX_set_rsa_padding(wctx, RSA_PKCS1_OAEP_PADDING) != 1 ||
     EVP_PKEY_CTX_set_rsa_oaep_md(wctx, EVP_sha1()) != 1 ||
     EVP_PKEY_CTX_set_rsa_mgf1_md(wctx, EVP_sha1()) != 1 ||
     EVP_PKEY_encrypt(wctx, NULL, &eKeyIvLen, keyIv, (size_t)keyIvLen) != 1) {
    qCCritical(lmcCoreLog(), "Session wrap failed");
    EVP_PKEY_CTX_free(wctx);
    EVP_PKEY_free(peerKey);
    free(keyIv);
    free(keyData);
    return QByteArray();
  }
  unsigned char* eKeyIv = (unsigned char*)malloc(eKeyIvLen);
  if(eKeyIv == NULL ||
     EVP_PKEY_encrypt(wctx, eKeyIv, &eKeyIvLen, keyIv, (size_t)keyIvLen) != 1) {
    qCCritical(lmcCoreLog(), "Session wrap failed");
    free(eKeyIv);
    EVP_PKEY_CTX_free(wctx);
    EVP_PKEY_free(peerKey);
    free(keyIv);
    free(keyData);
    return QByteArray();
  }
  EVP_PKEY_CTX_free(wctx);
  EVP_PKEY_free(peerKey);

  // Commit the session only once the sealed envelope exists: a failed wrap
  // must leave no phantom session behind (and must not clobber a previous
  // valid session for the same peer).
  EVP_CIPHER_CTX ectx, dctx2;
  EVP_EncryptInit_ex(ectx.ptr(), EVP_aes_256_cbc(), NULL, keyIv, keyIv + keyLen);
  encryptMap.insert(*lpszUserId, ectx);
  EVP_CIPHER_CTX_init(dctx2.ptr());
  EVP_DecryptInit_ex(dctx2.ptr(), EVP_aes_256_cbc(), NULL, keyIv, keyIv + keyLen);
  decryptMap.insert(*lpszUserId, dctx2);

  QByteArray baKeyIv((char*)eKeyIv, eKeyIvLen);

  free(keyIv);
  free(eKeyIv);
  free(keyData);

  return baKeyIv;
}

//	decrypts the aes key and iv with the private key. On failure the session
//	is left absent (fail closed): encrypt/decrypt for the peer then fail
//	through the existing unknown-peer path instead of chaining garbage.
void lmcCrypto::retreiveAES(QString* lpszUserId, QByteArray& aesKeyIv) {
  if(pKey == NULL) {
    qCCritical(lmcCoreLog(), "Session unwrap failed: no private key");
    return;
  }
  EVP_PKEY_CTX* rctx = EVP_PKEY_CTX_new(pKey, NULL);
  size_t keyIvLen = 0;
  if(rctx == NULL || EVP_PKEY_decrypt_init(rctx) != 1 ||
     EVP_PKEY_CTX_set_rsa_padding(rctx, RSA_PKCS1_OAEP_PADDING) != 1 ||
     EVP_PKEY_CTX_set_rsa_oaep_md(rctx, EVP_sha1()) != 1 ||
     EVP_PKEY_CTX_set_rsa_mgf1_md(rctx, EVP_sha1()) != 1 ||
     EVP_PKEY_decrypt(rctx, NULL, &keyIvLen, (unsigned char*)aesKeyIv.data(),
                      (size_t)aesKeyIv.length()) != 1) {
    qCCritical(lmcCoreLog(), "Session unwrap failed");
    EVP_PKEY_CTX_free(rctx);
    return;
  }
  unsigned char* keyIv = (unsigned char*)malloc(keyIvLen);
  if(keyIv == NULL ||
     EVP_PKEY_decrypt(rctx, keyIv, &keyIvLen, (unsigned char*)aesKeyIv.data(),
                      (size_t)aesKeyIv.length()) != 1) {
    qCCritical(lmcCoreLog(), "Session unwrap failed");
    free(keyIv);
    EVP_PKEY_CTX_free(rctx);
    return;
  }
  EVP_PKEY_CTX_free(rctx);

  int keyLen = 32;
  const int ivLen = EVP_CIPHER_iv_length(EVP_aes_256_cbc());
  if(keyIvLen != (size_t)(keyLen + ivLen)) {
    qCCritical(lmcCoreLog(), "Session unwrap failed: unexpected key material size");
    free(keyIv);
    return;
  }
  EVP_CIPHER_CTX ectx, dctx;
  EVP_EncryptInit_ex(ectx.ptr(), EVP_aes_256_cbc(), NULL, keyIv, keyIv + keyLen);
  encryptMap.insert(*lpszUserId, ectx);
  EVP_DecryptInit_ex(dctx.ptr(), EVP_aes_256_cbc(), NULL, keyIv, keyIv + keyLen);
  decryptMap.insert(*lpszUserId, dctx);

  free(keyIv);
}

bool lmcCrypto::hasSession(QString* lpszUserId) {
  return encryptMap.contains(*lpszUserId);
}

QByteArray lmcCrypto::encrypt(QString* lpszUserId, QByteArray& clearData) {
  int outLen = clearData.length() + AES_BLOCK_SIZE;
  unsigned char* outBuffer = (unsigned char*)malloc(outLen);
  if(outBuffer == NULL) {
    qCCritical(lmcCoreLog(), "Buffer not allocated");
    return QByteArray();
  }
  int foutLen = 0;

  EVP_CIPHER_CTX ctx = encryptMap.value(*lpszUserId);
  if(EVP_EncryptInit_ex(ctx.ptr(), NULL, NULL, NULL, NULL)) {
    if(EVP_EncryptUpdate(ctx.ptr(), outBuffer, &outLen, (unsigned char*)clearData.data(), clearData.length())) {
      if(EVP_EncryptFinal_ex(ctx.ptr(), outBuffer + outLen, &foutLen)) {
        outLen += foutLen;
        QByteArray byteArray((char*)outBuffer, outLen);
        free(outBuffer);
        return byteArray;
      }
    }
  }
  qCCritical(lmcCoreLog(), "Message encryption failed");
  free(outBuffer);
  return QByteArray();
}

QByteArray lmcCrypto::decrypt(QString* lpszUserId, QByteArray& cipherData) {
  int outLen = cipherData.length();
  unsigned char* outBuffer = (unsigned char*)malloc(outLen);
  if(outBuffer == NULL) {
    qCCritical(lmcCoreLog(), "Buffer not allocated");
    return QByteArray();
  }
  int foutLen = 0;

  EVP_CIPHER_CTX ctx = decryptMap.value(*lpszUserId);
  if(EVP_DecryptInit_ex(ctx.ptr(), NULL, NULL, NULL, NULL)) {
    if(EVP_DecryptUpdate(ctx.ptr(), outBuffer, &outLen, (unsigned char*)cipherData.data(), cipherData.length())) {
      if(EVP_DecryptFinal_ex(ctx.ptr(), outBuffer + outLen, &foutLen)) {
        outLen += foutLen;
        QByteArray byteArray((char*)outBuffer, outLen);
        free(outBuffer);
        return byteArray;
      }
    }
  }
  qCCritical(lmcCoreLog(), "Message decryption failed");
  free(outBuffer);
  return QByteArray();
}


//	Short, readable identity of this device's public key (SHA-256, first 16 bytes, grouped).
QString lmcCrypto::fingerprint(void) const {
  if(publicKey.isEmpty())
    return QString();
  const QByteArray h = QCryptographicHash::hash(publicKey, QCryptographicHash::Sha256).left(16).toHex().toUpper();
  QStringList parts;
  for(int i = 0; i < h.size(); i += 4)
    parts << QString::fromLatin1(h.mid(i, 4));
  return parts.join(QLatin1Char('-'));
}


// ---------------------------------------------------------------------------
//  Sealed boxes and signatures (store-and-forward relay)
// ---------------------------------------------------------------------------
namespace {
EVP_PKEY* parsePublicPem(const QByteArray& pem) {
  EVP_PKEY* key = NULL;
  OSSL_DECODER_CTX* dctx = OSSL_DECODER_CTX_new_for_pkey(
    &key, "PEM", NULL, "RSA", OSSL_KEYMGMT_SELECT_PUBLIC_KEY, NULL, NULL);
  BIO* bio = BIO_new_mem_buf(pem.constData(), pem.length());
  if(dctx == NULL || bio == NULL || OSSL_DECODER_from_bio(dctx, bio) != 1)
    key = NULL;
  OSSL_DECODER_CTX_free(dctx);
  BIO_free_all(bio);
  return key;
}
}  // namespace

//  Layout: 'S','1', u16 wrappedLen (BE), wrapped key, 12 byte iv, 16 byte tag, ciphertext.
QByteArray lmcCrypto::sealTo(const QByteArray& recipientPublicKeyPem, const QByteArray& plain) {
  if(plain.isEmpty() || plain.size() > 1024 * 1024)
    return QByteArray();
  EVP_PKEY* peer = parsePublicPem(recipientPublicKeyPem);
  if(peer == NULL)
    return QByteArray();
  unsigned char key[32], iv[12];
  if(RAND_bytes(key, sizeof(key)) != 1 || RAND_bytes(iv, sizeof(iv)) != 1) {
    EVP_PKEY_free(peer);
    return QByteArray();
  }
  QByteArray wrapped;
  EVP_PKEY_CTX* wctx = EVP_PKEY_CTX_new(peer, NULL);
  size_t wlen = 0;
  bool ok = wctx && EVP_PKEY_encrypt_init(wctx) == 1 &&
            EVP_PKEY_CTX_set_rsa_padding(wctx, RSA_PKCS1_OAEP_PADDING) == 1 &&
            EVP_PKEY_CTX_set_rsa_oaep_md(wctx, EVP_sha256()) == 1 &&
            EVP_PKEY_CTX_set_rsa_mgf1_md(wctx, EVP_sha256()) == 1 &&
            EVP_PKEY_encrypt(wctx, NULL, &wlen, key, sizeof(key)) == 1;
  if(ok) {
    wrapped.resize(int(wlen));
    ok = EVP_PKEY_encrypt(wctx, (unsigned char*)wrapped.data(), &wlen, key, sizeof(key)) == 1;
    wrapped.resize(int(wlen));
  }
  EVP_PKEY_CTX_free(wctx);
  EVP_PKEY_free(peer);
  if(!ok || wrapped.isEmpty() || wrapped.size() > 1024)
    return QByteArray();

  QByteArray ct(plain.size(), 0);
  unsigned char tag[16];
  int outLen = 0, finLen = 0;
  EVP_CIPHER_CTX_wrapper cctx;
  ok = EVP_EncryptInit_ex(cctx.ptr(), EVP_aes_256_gcm(), NULL, NULL, NULL) == 1 &&
       EVP_CIPHER_CTX_ctrl(cctx.ptr(), EVP_CTRL_GCM_SET_IVLEN, sizeof(iv), NULL) == 1 &&
       EVP_EncryptInit_ex(cctx.ptr(), NULL, NULL, key, iv) == 1 &&
       EVP_EncryptUpdate(cctx.ptr(), (unsigned char*)ct.data(), &outLen, (const unsigned char*)plain.constData(), plain.size()) == 1 &&
       EVP_EncryptFinal_ex(cctx.ptr(), (unsigned char*)ct.data() + outLen, &finLen) == 1 &&
       EVP_CIPHER_CTX_ctrl(cctx.ptr(), EVP_CTRL_GCM_GET_TAG, sizeof(tag), tag) == 1;
  OPENSSL_cleanse(key, sizeof(key));
  if(!ok)
    return QByteArray();
  ct.resize(outLen + finLen);

  QByteArray out;
  out.append("S1", 2);
  out.append(char((wrapped.size() >> 8) & 0xFF));
  out.append(char(wrapped.size() & 0xFF));
  out.append(wrapped);
  out.append((const char*)iv, sizeof(iv));
  out.append((const char*)tag, sizeof(tag));
  out.append(ct);
  return out;
}

QByteArray lmcCrypto::openSealed(const QByteArray& sealed) {
  if(pKey == NULL || sealed.size() < 2 + 2 + 12 + 16 + 1 || sealed.left(2) != "S1")
    return QByteArray();
  const int wlen = (uchar(sealed[2]) << 8) | uchar(sealed[3]);
  if(wlen <= 0 || wlen > 1024 || sealed.size() < 4 + wlen + 12 + 16 + 1)
    return QByteArray();
  const QByteArray wrapped = sealed.mid(4, wlen);
  const unsigned char* iv = (const unsigned char*)sealed.constData() + 4 + wlen;
  unsigned char tag[16];
  memcpy(tag, iv + 12, 16);
  const int ctOff = 4 + wlen + 12 + 16;
  const int ctLen = sealed.size() - ctOff;

  EVP_PKEY_CTX* rctx = EVP_PKEY_CTX_new(pKey, NULL);
  unsigned char key[256];
  size_t klen = sizeof(key);
  bool ok = rctx && EVP_PKEY_decrypt_init(rctx) == 1 &&
            EVP_PKEY_CTX_set_rsa_padding(rctx, RSA_PKCS1_OAEP_PADDING) == 1 &&
            EVP_PKEY_CTX_set_rsa_oaep_md(rctx, EVP_sha256()) == 1 &&
            EVP_PKEY_CTX_set_rsa_mgf1_md(rctx, EVP_sha256()) == 1 &&
            EVP_PKEY_decrypt(rctx, key, &klen, (const unsigned char*)wrapped.constData(), wrapped.size()) == 1 &&
            klen == 32;
  EVP_PKEY_CTX_free(rctx);
  if(!ok)
    return QByteArray();

  QByteArray plain(ctLen, 0);
  int outLen = 0, finLen = 0;
  EVP_CIPHER_CTX_wrapper cctx;
  ok = EVP_DecryptInit_ex(cctx.ptr(), EVP_aes_256_gcm(), NULL, NULL, NULL) == 1 &&
       EVP_CIPHER_CTX_ctrl(cctx.ptr(), EVP_CTRL_GCM_SET_IVLEN, 12, NULL) == 1 &&
       EVP_DecryptInit_ex(cctx.ptr(), NULL, NULL, key, iv) == 1 &&
       EVP_DecryptUpdate(cctx.ptr(), (unsigned char*)plain.data(), &outLen, (const unsigned char*)sealed.constData() + ctOff, ctLen) == 1 &&
       EVP_CIPHER_CTX_ctrl(cctx.ptr(), EVP_CTRL_GCM_SET_TAG, sizeof(tag), tag) == 1 &&
       EVP_DecryptFinal_ex(cctx.ptr(), (unsigned char*)plain.data() + outLen, &finLen) == 1;
  OPENSSL_cleanse(key, sizeof(key));
  if(!ok)
    return QByteArray();
  plain.resize(outLen + finLen);
  return plain;
}

QByteArray lmcCrypto::sign(const QByteArray& data) {
  if(pKey == NULL || data.isEmpty())
    return QByteArray();
  EVP_MD_CTX* mctx = EVP_MD_CTX_new();
  size_t slen = 0;
  QByteArray sig;
  bool ok = mctx && EVP_DigestSignInit(mctx, NULL, EVP_sha256(), NULL, pKey) == 1 &&
            EVP_DigestSignUpdate(mctx, data.constData(), data.size()) == 1 &&
            EVP_DigestSignFinal(mctx, NULL, &slen) == 1;
  if(ok) {
    sig.resize(int(slen));
    ok = EVP_DigestSignFinal(mctx, (unsigned char*)sig.data(), &slen) == 1;
    sig.resize(int(slen));
  }
  EVP_MD_CTX_free(mctx);
  return ok ? sig : QByteArray();
}

bool lmcCrypto::verify(const QByteArray& publicKeyPem, const QByteArray& data, const QByteArray& signature) {
  if(data.isEmpty() || signature.isEmpty() || signature.size() > 1024)
    return false;
  EVP_PKEY* peer = parsePublicPem(publicKeyPem);
  if(peer == NULL)
    return false;
  EVP_MD_CTX* mctx = EVP_MD_CTX_new();
  const bool ok = mctx && EVP_DigestVerifyInit(mctx, NULL, EVP_sha256(), NULL, peer) == 1 &&
                  EVP_DigestVerifyUpdate(mctx, data.constData(), data.size()) == 1 &&
                  EVP_DigestVerifyFinal(mctx, (const unsigned char*)signature.constData(), signature.size()) == 1;
  EVP_MD_CTX_free(mctx);
  EVP_PKEY_free(peer);
  return ok;
}
