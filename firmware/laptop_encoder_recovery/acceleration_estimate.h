#pragma once
#include <math.h>
#include <stdint.h>

// Least-squares speed slope across about half a second of unique source times.
// It is an encoder-derived average acceleration, with measurement-window delay.
template<unsigned Capacity, uint64_t MinimumSpan, uint64_t MaximumSpan, uint64_t FilterTauUs=0>
struct AccelerationSlope {
  float value=0,raw_value=0;
  bool valid=false;
  uint64_t start_us=0,end_us=0;
  void update(uint64_t source,float speed) {
    if(!source || !isfinite(speed)) return;
    if(size_ && source==times_[size_-1]) return;
    if(size_ && (source<times_[size_-1] || source-times_[size_-1]>250000)) {
      size_=0; filter_source_=0; valid=false;
    }
    if(size_==Capacity) {
      for(unsigned i=1;i<Capacity;++i) { times_[i-1]=times_[i]; speeds_[i-1]=speeds_[i]; }
      --size_;
    }
    times_[size_]=source; speeds_[size_]=speed; ++size_;
    start_us=times_[0]; end_us=source;
    valid=size_>=3 && end_us-start_us>=MinimumSpan && end_us-start_us<=MaximumSpan;
    if(!valid) { filter_source_=0; return; }
    double sx=0,sy=0,sxx=0,sxy=0;
    for(unsigned i=0;i<size_;++i) {
      const double x=double(times_[i]-start_us)/1e6;
      sx+=x; sy+=speeds_[i]; sxx+=x*x; sxy+=x*speeds_[i];
    }
    const double denominator=size_*sxx-sx*sx;
    valid=denominator>0;
    if(valid) {
      raw_value=float((size_*sxy-sx*sy)/denominator);
      if(!filter_source_ || !FilterTauUs) value=raw_value;
      else {
        const float dt=float(source-filter_source_);
        const float alpha=1.0f-expf(-dt/float(FilterTauUs));
        value+=alpha*(raw_value-value);
      }
      filter_source_=source;
    } else filter_source_=0;
  }
private:
  uint64_t times_[Capacity]={};
  float speeds_[Capacity]={};
  unsigned size_=0;
  uint64_t filter_source_=0;
};

using AccelerationEstimate=AccelerationSlope<6,400000,800000,350000>;
using ControlAccelerationEstimate=AccelerationSlope<5,300000,700000,200000>;
