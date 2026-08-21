#include <iostream>
#include <cstdint>
#include <array>
#include <iomanip>


struct FrameHeader {
  std::uint16_t body_len;
  std::uint8_t msg_type;
  std::uint8_t version;
};

std::array<std::uint8_t,4> encode_header(const FrameHeader& header)
{
  std::array<std::uint8_t, 4> out{};

  out[0] = header.body_len & 0xFF;
  out[1] = header.body_len >> 8;
  out[2] = header.msg_type;
  out[3] = header.version;

  return out;


}

FrameHeader decode_header(const std::array<std::uint8_t, 4>& decodeme)
{
  FrameHeader fh;
  fh.body_len = (static_cast<uint16_t>(decodeme[1]) << 8 | static_cast<uint8_t>(decodeme[0]));
  fh.msg_type = decodeme[2];
  fh.version = decodeme[3];

  return fh;
}

int main()
{
  FrameHeader header{
    0x1234,
    0x07,
    0x01
  };

  std::array<std::uint8_t, 4> encoded = encode_header(header);

  std::cout << "encoded bytes" << '\n';
  for ( auto element : encoded)
  {
    std::cout << std::hex << static_cast<int>(element) << '\n';

  }

  FrameHeader fh = decode_header(encoded);
  
  std::cout << "decoded" << '\n';


  std::cout << std::hex << static_cast<int>(fh.body_len) << '\n' << std::hex << static_cast<int>(fh.msg_type) << '\n' << std::hex << static_cast<int>(fh.version) << '\n';
}
