#include "ProviderTrust.h"

#include <cstdlib>
#include <cstring>
#include <new>

namespace model_api {
namespace {

struct Decoder {
  br_pem_decoder_context pem;
  br_x509_decoder_context certificate;
  String subject;
  bool outOfMemory = false;
};

void CollectSubject(void* context, const void* bytes, size_t length) {
  auto& decoder = *static_cast<Decoder*>(context);
  if (length && !decoder.subject.concat(static_cast<const char*>(bytes), length)) {
    decoder.outOfMemory = true;
  }
}

void DecodeCertificate(void* context, const void* bytes, size_t length) {
  br_x509_decoder_push(static_cast<br_x509_decoder_context*>(context), bytes, length);
}

}  // namespace

ProviderTrust::~ProviderTrust() {
  for (size_t i = 0; i < count_; ++i) {
    free(anchors_[i].dn.data);  // One allocation owns the subject and key bytes.
  }
  free(anchors_);
}

ProviderTrust::Result ProviderTrust::Add(const String& subject, br_x509_decoder_context& certificate) {
  const auto* key = br_x509_decoder_get_pkey(&certificate);
  if (!subject.length() || !key || (key->key_type != BR_KEYTYPE_RSA && key->key_type != BR_KEYTYPE_EC)) {
    return Result::Invalid;
  }
  const bool rsa = key->key_type == BR_KEYTYPE_RSA;
  const size_t keyBytes = rsa ? key->key.rsa.nlen + key->key.rsa.elen : key->key.ec.qlen;
  auto* grown = static_cast<br_x509_trust_anchor*>(realloc(anchors_, (count_ + 1) * sizeof(*anchors_)));
  if (!grown) {
    return Result::NoMemory;
  }
  anchors_ = grown;
  auto* data = static_cast<unsigned char*>(malloc(subject.length() + keyBytes));
  if (!data) {
    return Result::NoMemory;
  }
  auto& anchor = anchors_[count_++];
  anchor.dn = {data, subject.length()};
  memcpy(data, subject.c_str(), subject.length());
  data += subject.length();
  anchor.flags = br_x509_decoder_isCA(&certificate) ? BR_X509_TA_CA : 0;
  anchor.pkey = *key;
  if (rsa) {
    memcpy(data, key->key.rsa.n, key->key.rsa.nlen);
    anchor.pkey.key.rsa.n = data;
    data += key->key.rsa.nlen;
    memcpy(data, key->key.rsa.e, key->key.rsa.elen);
    anchor.pkey.key.rsa.e = data;
  } else {
    memcpy(data, key->key.ec.q, keyBytes);
    anchor.pkey.key.ec.q = data;
  }
  return Result::Ready;
}

ProviderTrust::Result ProviderTrust::Load(const char* pem, size_t length) {
  std::unique_ptr<Decoder> decoder(new (std::nothrow) Decoder);
  if (!decoder) {
    return Result::NoMemory;
  }
  br_pem_decoder_init(&decoder->pem);
  bool inObject = false;
  bool certificate = false;
  // A final newline also accepts a PEM ending immediately after its footer.
  for (size_t offset = 0; offset <= length;) {
    // The ESP8266 BearSSL decoder accepts both RAM and PROGMEM input.
    const bool finalNewline = offset == length;
    offset += br_pem_decoder_push(&decoder->pem, finalNewline ? "\n" : pem + offset,
                                  finalNewline ? 1 : length - offset);
    switch (br_pem_decoder_event(&decoder->pem)) {
      case BR_PEM_BEGIN_OBJ: {
        inObject = true;
        const char* name = br_pem_decoder_name(&decoder->pem);
        certificate = !strcmp(name, "CERTIFICATE") || !strcmp(name, "X509 CERTIFICATE");
        decoder->subject.clear();
        br_x509_decoder_init(&decoder->certificate, CollectSubject, decoder.get(), nullptr, nullptr);
        br_pem_decoder_setdest(&decoder->pem, certificate ? DecodeCertificate : nullptr, &decoder->certificate);
        break;
      }
      case BR_PEM_END_OBJ:
        inObject = false;
        if (certificate) {
          if (decoder->outOfMemory) {
            return Result::NoMemory;
          }
          const auto result = Add(decoder->subject, decoder->certificate);
          if (result != Result::Ready) {
            return result;
          }
        }
        break;
      case BR_PEM_ERROR:
        return Result::Invalid;
    }
  }
  return count_ && !inObject ? Result::Ready : Result::Invalid;
}

}  // namespace model_api
