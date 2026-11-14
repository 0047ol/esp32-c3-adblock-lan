#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Validate the complete ESP application envelope from the received bytes.
// esp_ota_set_boot_partition still verifies the image hash/chip on Flash.
// This guard prevents an old valid tail in the inactive slot from making a
// newly uploaded prefix appear complete. No whole-image copy or allocation.
class FirmwareImage {
  enum State:uint8_t {Header,SegmentHeader,SegmentData,Padding,Checksum,Hash,Done,Invalid};
  State state=Header;
  uint8_t header[24]={},used=0,segments=0,checksum=0xef;
  uint32_t position=0,remaining=0,limit=0x150000;
  bool appendedHash=false;
  static uint32_t little(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
  bool bad(){state=Invalid;return false;}
  void nextSegment(){
    if(--segments){state=SegmentHeader;used=0;}
    else{
      remaining=15-(position&15);
      state=remaining?Padding:Checksum;
    }
  }
 public:
  void reset(uint32_t maxBytes=0x150000){*this=FirmwareImage();limit=maxBytes;}
  bool write(const uint8_t* data,size_t bytes){
    if(state==Invalid||bytes>limit-position)return bad();
    while(bytes){
      if(state==Done)return bad();
      if(state==Header||state==SegmentHeader){
        uint8_t wanted=state==Header?24:8;
        size_t n=wanted-used;if(n>bytes)n=bytes;
        memcpy(header+used,data,n);used+=n;position+=n;data+=n;bytes-=n;
        if(used<wanted)continue;
        if(state==Header){
          if(header[0]!=0xe9||!header[1]||header[1]>16||header[23]>1)return bad();
          segments=header[1];appendedHash=header[23]==1;state=SegmentHeader;used=0;
        }else{
          remaining=little(header+4);
          if(remaining>limit-position)return bad();
          state=SegmentData;
          if(!remaining)nextSegment();
        }
      }else if(state==SegmentData||state==Padding||state==Hash){
        size_t n=remaining;if(n>bytes)n=bytes;
        if(state==SegmentData)for(size_t i=0;i<n;++i)checksum^=data[i];
        position+=n;remaining-=n;data+=n;bytes-=n;
        if(!remaining){
          if(state==SegmentData)nextSegment();
          else if(state==Padding)state=Checksum;
          else state=Done;
        }
      }else if(state==Checksum){
        if(*data!=checksum)return bad();
        ++data;--bytes;++position;
        if(appendedHash){remaining=32;state=Hash;}else state=Done;
      }else return bad();
    }
    return true;
  }
  bool complete()const{return state==Done;}
  uint32_t size()const{return position;}
};
