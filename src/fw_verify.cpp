#include "fw_verify.h"

#include <mbedtls/ecdsa.h>
#include <mbedtls/ecp.h>
#include <string.h>

#include "fw_sign_key.h"

void FwVerifier::begin() {
  reset();
  mbedtls_md_init(&md_);
  active_ = mbedtls_md_setup(&md_, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0) == 0 && mbedtls_md_starts(&md_) == 0;
  if (!active_) mbedtls_md_free(&md_);
}

void FwVerifier::reset() {
  if (active_) mbedtls_md_free(&md_);
  active_ = false;
  tailLen_ = 0;
}

void FwVerifier::feed(const uint8_t *data, size_t len) {
  if (!active_) return;
  size_t total = tailLen_ + len;
  if (total <= FW_TRAILER_LEN) {
    memcpy(tail_ + tailLen_, data, len);
    tailLen_ = total;
    return;
  }
  size_t hashLen = total - FW_TRAILER_LEN;
  size_t fromTail = hashLen < tailLen_ ? hashLen : tailLen_;
  mbedtls_md_update(&md_, tail_, fromTail);
  size_t fromData = hashLen - fromTail;
  mbedtls_md_update(&md_, data, fromData);
  uint8_t next[FW_TRAILER_LEN];
  size_t keepTail = tailLen_ - fromTail;
  memcpy(next, tail_ + fromTail, keepTail);
  memcpy(next + keepTail, data + fromData, len - fromData);
  memcpy(tail_, next, FW_TRAILER_LEN);
  tailLen_ = FW_TRAILER_LEN;
}

bool FwVerifier::finish() {
  if (!active_) return false;
  uint8_t hash[32];
  bool trailerOk = mbedtls_md_finish(&md_, hash) == 0 && tailLen_ == FW_TRAILER_LEN && memcmp(tail_ + FW_SIG_LEN, FW_SIG_MAGIC, 8) == 0;
  reset();
  if (!trailerOk) return false;

  mbedtls_ecp_group grp;
  mbedtls_ecp_point q;
  mbedtls_mpi r, s;
  mbedtls_ecp_group_init(&grp);
  mbedtls_ecp_point_init(&q);
  mbedtls_mpi_init(&r);
  mbedtls_mpi_init(&s);
  bool ok = mbedtls_ecp_group_load(&grp, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
            mbedtls_ecp_point_read_binary(&grp, &q, FW_SIGN_KEY, sizeof(FW_SIGN_KEY)) == 0 &&
            mbedtls_mpi_read_binary(&r, tail_, 32) == 0 &&
            mbedtls_mpi_read_binary(&s, tail_ + 32, 32) == 0 &&
            mbedtls_ecdsa_verify(&grp, hash, sizeof(hash), &q, &r, &s) == 0;
  mbedtls_mpi_free(&s);
  mbedtls_mpi_free(&r);
  mbedtls_ecp_point_free(&q);
  mbedtls_ecp_group_free(&grp);
  return ok;
}
