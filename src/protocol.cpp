#include "../include/protocol.hpp"
#include <iostream>
#include <optional>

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

std::optional<std::vector<std::uint8_t>> encode_frame(const Frame& frame)
{
  std::vector<uint8_t> encoded;
  if(frame.body.size() < frame.header.body_len || frame.body.size() > frame.header.body_len)
  {
    std::cout << "Invalid Body Size\n";
    return std::nullopt;
  }

  std::array<uint8_t, 4> x = encode_header(frame.header);
  for ( auto element : x )
  {
    encoded.push_back(element);
  }
  for ( auto element : frame.body )
  {
    encoded.push_back(element);
  }
  return encoded;
}

std::optional<Frame> decode_frame(const std::vector<std::uint8_t>& decodeme)
{
  Frame frame;
  std::array<uint8_t, 4> x;
  if(decodeme.size() >= 4 )
  {
    for ( int i = 0 ; i < 4 ; i++ )
    {
      x[i] = decodeme[i];
    }
    frame.header = decode_header(x);


  }
  else {
    return std::nullopt;
  }
  if(decodeme.size()-4 == static_cast<int>(frame.header.body_len))
  {
      for ( std::size_t i = 4; i < decodeme.size(); i++)
      {
        frame.body.push_back(decodeme[i]);
      }
      


  }
  return frame;

}


