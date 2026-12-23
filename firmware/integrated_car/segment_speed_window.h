#pragma once
#include <stdint.h>

// Bench speed estimate across observed contiguous segments. Missing intervals
// contribute neither angle nor duration. Coverage is exposed for validation.
struct SegmentSpeedWindow {
  float speed=0,coverage=0;
  uint64_t source_us=0;
  bool valid=false;
  void update(uint64_t start,uint64_t end,int32_t delta,float scale) {
    if(!start || end<=start || end-start>=3000 || end==last_end_) return;
    if(last_end_ && (end<last_end_ || start<last_end_ || start-last_end_>=25000)) {
      anchor_=0; covered_=0; counts_=0; valid=false;
    }
    if(!anchor_) anchor_=start;
    last_end_=end;
    covered_+=end-start; counts_+=delta;
    const uint64_t elapsed=end-anchor_;
    if(elapsed<100000) return;
    coverage=float(covered_)/float(elapsed);
    valid=elapsed<=150000 && coverage>=.8f && coverage<=1.001f;
    if(valid) { speed=float(double(counts_)*scale*1e6/double(covered_)); source_us=end; }
    anchor_=end; covered_=0; counts_=0;
  }
private:
  uint64_t anchor_=0,last_end_=0,covered_=0;
  int64_t counts_=0;
};
