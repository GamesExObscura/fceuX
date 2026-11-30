#pragma once
#include "NetPlayMsgDef.h"
#include <cstring>
inline bool privateMessageValid(void* data, size_t size) {
  if(size < sizeof(netPlayMsgHdr)) return false;
  auto* header = static_cast<netPlayMsgHdr*>(data);
  if(netPlayByteSwap(header->msgSize) != size) return false;
  switch(netPlayByteSwap(header->msgId)) {
    case NETPLAY_ROOM_STATUS:
      return size == sizeof(netPlayRoomStatus) &&
             (netPlayByteSwap(static_cast<netPlayRoomStatus*>(data)->flags) & ~3u) == 0;
    case NETPLAY_AUTH_REQ: return size == sizeof(netPlayAuthReq);
    case NETPLAY_AUTH_RESP: {
      auto* auth = static_cast<netPlayAuthResp*>(data);
      return size == sizeof(*auth) && std::memchr(auth->userName, 0, sizeof(auth->userName)) && std::memchr(auth->pswd, 0, sizeof(auth->pswd)) && auth->playerId >= NETPLAY_SPECTATOR && auth->playerId <= NETPLAY_PLAYER4;
    }
    case NETPLAY_RUN_FRAME_REQ: return size == sizeof(netPlayRunFrameReq);
    case NETPLAY_CLIENT_STATE: return size == sizeof(netPlayClientState);
    case NETPLAY_PING_REQ: return size == sizeof(netPlayPingReq);
    case NETPLAY_PING_RESP: return size == sizeof(netPlayPingResp);
    case NETPLAY_SYNC_STATE_REQ:
    case NETPLAY_CLIENT_PAUSE_REQ:
    case NETPLAY_CLIENT_UNPAUSE_REQ:
    case NETPLAY_UNLOAD_ROM_REQ: return size == sizeof(netPlayMsgHdr);
    case NETPLAY_SYNC_STATE_RESP: {
      if(size < sizeof(netPlayLoadStateResp)) return false;
      auto* state = static_cast<netPlayLoadStateResp*>(data);
      auto frames = netPlayByteSwap(state->numCtrlFrames), cheats = netPlayByteSwap(state->numCheats), bytes = netPlayByteSwap(state->stateSize);
      if(frames > netPlayLoadStateResp::MaxCtrlFrames || cheats > netPlayLoadStateResp::MaxCheats || bytes < 16 || bytes > 1024 * 1024 ||
         sizeof(*state) + size_t(frames) * sizeof(netPlayLoadStateResp::CtrlData) + size_t(cheats) * sizeof(netPlayLoadStateResp::CheatData) + bytes != size) return false;
      auto* codes = reinterpret_cast<netPlayLoadStateResp::CheatData*>(static_cast<char*>(data) + sizeof(*state) + size_t(frames) * sizeof(netPlayLoadStateResp::CtrlData));
      for(uint32_t i = 0; i < cheats; ++i) if(!std::memchr(codes[i].name, 0, sizeof(codes[i].name))) return false;
      return true;
    }
    case NETPLAY_ERROR_MSG:
    case NETPLAY_INFO_MSG:
    case NETPLAY_CHAT_MSG: {
      const size_t prefix = sizeof(netPlayMsgHdr) + sizeof(uint32_t) + sizeof(uint16_t);
      if(size <= prefix) return false;
      uint16_t networkLength;
      std::memcpy(&networkLength, static_cast<char*>(data) + prefix - sizeof(networkLength), sizeof(networkLength));
      auto length = netPlayByteSwap(networkLength);
      return size > prefix + length && static_cast<char*>(data)[prefix + length] == 0;
    }
    default: return false;
  }
}
