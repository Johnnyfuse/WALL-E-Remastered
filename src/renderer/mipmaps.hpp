#pragma once

// The verified material bank holds square A8R8G8B8 planes. The caller has
// uploaded level zero and no longer needs the CPU copy. Reduce it in place,
// writing each level once without asking the driver to read a previous level.
static bool uploadMaterialMips(IDirect3DTexture9* texture,DWORD* pixels,UINT side){
    if(!side||(side&(side-1)))return false;
    UINT levels=texture->GetLevelCount();
    for(UINT level=1;level<levels;level++){
        if(side<2)return false;
        UINT half=side/2;
        for(UINT y=0;y<half;y++){
            for(UINT x=0;x<half;x++){
                const DWORD* q=pixels+2*(y*side+x);
                // Independent 16-bit lanes, with the same half-up rounding as
                // D3DX_FILTER_BOX on the four linear material channels.
                auto pair=[&](unsigned shift){
                    constexpr DWORD mask=0x00ff00ffu;
                    DWORD sum=((q[0]>>shift)&mask)+((q[1]>>shift)&mask)+
                              ((q[side]>>shift)&mask)+((q[side+1]>>shift)&mask);
                    return ((sum+0x00020002u)>>2)&mask;
                };
                pixels[y*half+x]=pair(0)|(pair(8)<<8);
            }
        }
        D3DLOCKED_RECT r={};
        if(FAILED(texture->LockRect(level,&r,nullptr,0)))return false;
        for(UINT y=0;y<half;y++)
            memcpy(static_cast<BYTE*>(r.pBits)+y*r.Pitch,pixels+y*half,half*sizeof(DWORD));
        if(FAILED(texture->UnlockRect(level)))return false;
        side=half;
    }
    return side==1;
}
