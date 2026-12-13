    IDirect3DTexture9* grain=nullptr;
    bool micro(){
        // Periodic fine surface. Filter each octave through the mip chain.
        const int n=256;
        if(FAILED(d->CreateTexture(n,n,0,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&grain,nullptr)))return false;
        std::vector<float> v(n*n);
        unsigned z=2381491;
        for(auto& p:v){z^=z<<13;z^=z>>17;z^=z<<5;p=(z&65535)/65535.f-.5f;}
        auto at=[&](int x,int y){return v[(y&255)*n+(x&255)];};
        auto height=[&](int x,int y){
            float a=at(x,y)*.65f;
            for(int k=2;k<=8;k*=2){
                int i=(x&255)/k,j=(y&255)/k;
                float u=float(x&(k-1))/k,b=float(y&(k-1))/k;
                int l=(i+1)%(n/k),m=(j+1)%(n/k);
                float q=(at(i,j)*(1-u)+at(l,j)*u)*(1-b)+(at(i,m)*(1-u)+at(l,m)*u)*b;
                a+=q*.58f;
            }
            return a;
        };
        D3DLOCKED_RECT lock={};
        if(FAILED(grain->LockRect(0,&lock,nullptr,0)))return false;
        for(int y=0;y<n;y++){
            DWORD* row=(DWORD*)((BYTE*)lock.pBits+y*lock.Pitch);
            for(int x=0;x<n;x++){
                float a=height(x-1,y)-height(x+1,y),b=height(x,y-1)-height(x,y+1);
                row[x]=0xff000000|(byteVal(.5f+.5f*a)<<16)|(byteVal(.5f+.5f*b)<<8)|byteVal(.5f+.72f*height(x,y));
            }
        }
        grain->UnlockRect(0);
        using Mips=HRESULT(WINAPI *)(IDirect3DBaseTexture9*,const PALETTEENTRY*,UINT,DWORD);
        auto mips=(Mips)GetProcAddress(GetModuleHandleW(L"d3dx9_32.dll"),"D3DXFilterTexture");
        return mips && SUCCEEDED(mips(grain,nullptr,0,5));
    }
