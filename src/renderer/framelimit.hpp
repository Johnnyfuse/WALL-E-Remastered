#pragma once

// Pace the primary swap chain only. Never change the system timer resolution.
// Each device owns its clock, which is discarded on Reset or device loss.
class FrameLimit {
    HANDLE timer=nullptr;
    LONGLONG frequency=0,period=0,next=0;
    static LONGLONG counter(){
        LARGE_INTEGER n={};
        QueryPerformanceCounter(&n);
        return n.QuadPart;
    }
public:
    explicit FrameLimit(UINT fps){
        if(!fps)return;
        LARGE_INTEGER f={};
        if(!QueryPerformanceFrequency(&f)||f.QuadPart<=0)return;
        frequency=f.QuadPart;
        period=(frequency+fps/2)/fps;
        constexpr DWORD highResolution=0x00000002;
        timer=CreateWaitableTimerExW(nullptr,nullptr,highResolution,TIMER_MODIFY_STATE|SYNCHRONIZE);
        if(!timer)timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
    }
    FrameLimit(const FrameLimit&)=delete;
    FrameLimit& operator=(const FrameLimit&)=delete;
    ~FrameLimit(){if(timer)CloseHandle(timer);}
    void reset(){next=0;}
    void pace(){
        if(!period)return;
        LONGLONG now=counter();
        if(next>now){
            LONGLONG remaining=next-now;
            LARGE_INTEGER due={};
            due.QuadPart=-1-remaining*10000000/frequency;
            if(timer&&SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))
                WaitForSingleObject(timer,100);
            else
                Sleep(static_cast<DWORD>((remaining*1000+frequency-1)/frequency));
            now=counter();
        }
        // Compensate for timer jitter only. No burst of catch-up frames after a stall.
        if(!next||now-next>frequency/2000)next=now;
        next+=period;
    }
};
