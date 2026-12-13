#pragma once
#include <algorithm>

// Developer level starts only. A fixed buffer bounds memory and avoids storing
// any player data. Include stalls in the window in which they end.
class FrameStats {
    LONGLONG hz=0,last=0,begin=0,warm=0;
    float intervals[4096];
    unsigned count=0,slow=0;
public:
    FrameStats(){
        if(GetFileAttributesW((modRoot()+L"Session\\route").c_str())==INVALID_FILE_ATTRIBUTES)return;
        LARGE_INTEGER f={};
        if(QueryPerformanceFrequency(&f))hz=f.QuadPart;
    }
    void reset(){last=begin=warm=0;count=slow=0;}
    void presented(){
        if(!hz)return;
        LARGE_INTEGER stamp={};
        QueryPerformanceCounter(&stamp);
        LONGLONG now=stamp.QuadPart;
        if(!warm)warm=now+hz*6;
        if(now<warm)return;
        if(!begin){begin=last=now;return;}
        float dt=static_cast<float>((now-last)*1000.0/hz);
        intervals[count++]=dt;
        if(dt>1000.f/30.f)++slow;
        last=now;
        if(now-begin<5*hz&&count<4096)return;
        unsigned i=(count*99+99)/100-1;
        std::nth_element(intervals,intervals+i,intervals+count);
        report("DevStats seconds=%.2f frames=%u fps=%.2f p99_ms=%.2f over_33ms=%u",
               double(now-begin)/hz,count,double(count)*hz/(now-begin),intervals[i],slow);
        begin=now;count=slow=0;
    }
};
