#ifndef ES_CORE_UTILS_MD5_H
#define ES_CORE_UTILS_MD5_H

#include "es_rust_text.h"

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>

// MD5 of strings or byte arrays, computed by rust/es-utils/src/md5.rs.
//
// usage: 1) feed it blocks of bytes with update()
//        2) finalize()
//        3) get the hexdigest() string
//        or
//        MD5(std::string).hexdigest()
class MD5
{
public:
  typedef unsigned int size_type;   // must be 32bit

  MD5();
  MD5(const std::string& text);
  MD5(char* input, long length);

  void update(const unsigned char* data, size_type length);
  void update(const char* data, size_type length);
  MD5& finalize();
  std::string hexdigest() const;   // empty before finalize()
  friend std::ostream& operator<<(std::ostream& out, const MD5& md5);

private:
  EsMd5 mState;
  uint8_t mDigest[16];
  bool mFinalized;
};

std::string md5(const std::string& str);

#endif
