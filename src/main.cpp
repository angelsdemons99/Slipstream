#include <iostream>
#include <iomanip>
#include "../include/protocol.hpp"
#include <optional>

int main()
{
  FrameHeader header{
    5,
    0x07,
    0x01
  };
  
  std::vector<uint8_t> body = {0x01,0x09,0x04,0x03,0x06};

  Frame frame {
    header,
    body
    
  };

  std::array<std::uint8_t, 4> encoded = encode_header(header);

  std::cout << "encoded header" << '\n';
  for ( auto element : encoded)
  {
    std::cout << std::hex << static_cast<int>(element) << ' ';

  }
  std::cout << '\n';

  FrameHeader fh = decode_header(encoded);
  
  std::cout << "decoded header" << '\n';


  std::cout << std::hex << static_cast<int>(fh.body_len) << ' ' << std::hex << static_cast<int>(fh.msg_type) << ' ' << std::hex << static_cast<int>(fh.version) << ' ' << '\n';
  
  auto encoded_frame = encode_frame(frame);

  if(!encoded_frame)
  {
    std::cout << "Encoding failed.\n";
    return 1;
  }

  std::cout << "encoded frame" << '\n';

  for ( auto element : *encoded_frame)
  {
    std::cout << std::hex << static_cast<int>(element) << ' ';
  }
  
  std::cout << '\n';

  auto new_frame = decode_frame(*encoded_frame);
  if(!new_frame)
  {
    std::cout << "Decoding failed.\n";
    return 1;
  }
  std::cout << "Decoded Frame: " << '\n';
  std::cout << std::hex << static_cast<int>(new_frame->header.body_len) << ' ' << std::hex << static_cast<int>(new_frame->header.msg_type) << ' ' << std::hex << static_cast<int>(new_frame->header.version) << ' ';

  for ( auto element : new_frame->body)
  {
    std::cout << std::hex << static_cast<int>(element) << ' ';
 
  }
  std::cout << '\n';
  
  
}
