#include "test_certificate.h"

#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <memory>

namespace test_support {

namespace {

using PkeyPtr = std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)>;
using PkeyCtxPtr =
    std::unique_ptr<EVP_PKEY_CTX, decltype(&EVP_PKEY_CTX_free)>;
using X509Ptr = std::unique_ptr<X509, decltype(&X509_free)>;
using BioPtr = std::unique_ptr<BIO, decltype(&BIO_free)>;

bool AddExtension(X509* certificate, int nid, const char* value) {
    X509V3_CTX context;
    X509V3_set_ctx_nodb(&context);
    X509V3_set_ctx(&context, certificate, certificate, nullptr, nullptr, 0);

    X509_EXTENSION* extension = X509V3_EXT_conf_nid(
        nullptr, &context, nid, const_cast<char*>(value));
    if (extension == nullptr)
        return false;

    const int result = X509_add_ext(certificate, extension, -1);
    X509_EXTENSION_free(extension);
    return result == 1;
}

std::string BioToString(BIO* bio) {
    BUF_MEM* memory = nullptr;
    BIO_get_mem_ptr(bio, &memory);
    if (memory == nullptr || memory->data == nullptr)
        return {};
    return std::string(memory->data, memory->length);
}

} // namespace

TestCertificate GenerateTestCertificate() {
    TestCertificate result;

    PkeyCtxPtr key_context(
        EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr), &EVP_PKEY_CTX_free);
    if (!key_context)
        return result;
    if (EVP_PKEY_keygen_init(key_context.get()) <= 0)
        return result;
    if (EVP_PKEY_CTX_set_rsa_keygen_bits(key_context.get(), 2048) <= 0)
        return result;

    EVP_PKEY* raw_key = nullptr;
    if (EVP_PKEY_keygen(key_context.get(), &raw_key) <= 0 || raw_key == nullptr)
        return result;
    PkeyPtr key(raw_key, &EVP_PKEY_free);

    X509Ptr certificate(X509_new(), &X509_free);
    if (!certificate)
        return result;

    X509_set_version(certificate.get(), 2); // X.509 v3
    ASN1_INTEGER_set(X509_get_serialNumber(certificate.get()), 1);
    X509_gmtime_adj(X509_get_notBefore(certificate.get()), 0);
    X509_gmtime_adj(X509_get_notAfter(certificate.get()),
                    60LL * 60 * 24 * 365 * 10);
    X509_set_pubkey(certificate.get(), key.get());

    X509_NAME* name = X509_get_subject_name(certificate.get());
    const unsigned char common_name[] = "Simple HTTP Client Test CA";
    if (X509_NAME_add_entry_by_txt(
            name, "CN", MBSTRING_ASC, common_name, -1, -1, 0) != 1) {
        return result;
    }
    if (X509_set_issuer_name(certificate.get(), name) != 1)
        return result;

    if (!AddExtension(certificate.get(), NID_basic_constraints,
                      "critical,CA:TRUE") ||
        !AddExtension(certificate.get(), NID_key_usage,
                      "critical,digitalSignature,keyEncipherment,keyCertSign") ||
        !AddExtension(certificate.get(), NID_ext_key_usage, "serverAuth") ||
        !AddExtension(certificate.get(), NID_subject_alt_name,
                      "DNS:localhost,IP:127.0.0.1")) {
        return result;
    }

    if (X509_sign(certificate.get(), key.get(), EVP_sha256()) == 0)
        return result;

    BioPtr certificate_bio(BIO_new(BIO_s_mem()), &BIO_free);
    BioPtr key_bio(BIO_new(BIO_s_mem()), &BIO_free);
    if (!certificate_bio || !key_bio)
        return result;

    if (PEM_write_bio_X509(certificate_bio.get(), certificate.get()) != 1)
        return result;
    if (PEM_write_bio_PrivateKey(key_bio.get(), key.get(), nullptr, nullptr,
                                 0, nullptr, nullptr) != 1) {
        return result;
    }

    result.certificate_pem = BioToString(certificate_bio.get());
    result.private_key_pem = BioToString(key_bio.get());
    return result;
}

} // namespace test_support
