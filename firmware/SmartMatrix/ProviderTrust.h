#pragma once

#include <CertStoreBearSSL.h>
#include <memory>

namespace model_api {

// Prepared once, before replacing the active settings. BearSSL borrows these
// anchors for the duration of a handshake.
class ProviderTrust final : public BearSSL::CertStoreBase {
 public:
  enum class Result { Ready, Invalid, NoMemory };
  Result Load(const char* pem, size_t length);
  ~ProviderTrust() override;
  ProviderTrust() = default;
  ProviderTrust(const ProviderTrust&) = delete;
  ProviderTrust& operator=(const ProviderTrust&) = delete;

  void installCertStore(br_x509_minimal_context* ctx) override {
    ctx->trust_anchors = anchors_;
    ctx->trust_anchors_num = count_;
  }

 private:
  Result Add(const String& subject, br_x509_decoder_context& certificate);
  br_x509_trust_anchor* anchors_ = nullptr;
  size_t count_ = 0;
};

}  // namespace model_api
