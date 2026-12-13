static unsigned fp(const void* ptr,size_t bytes,unsigned h=2166136261u){
    for(auto p=(const unsigned char*)ptr;bytes;--bytes) h=(h^*p++)*16777619u;
    return h;
}
static unsigned texId(IDirect3DTexture9* tex,D3DSURFACE_DESC a){
    D3DLOCKED_RECT r={};
    if(FAILED(tex->LockRect(0,&r,nullptr,D3DLOCK_READONLY)))return 0;
    UINT rows=a.Height,stride=a.Width*(a.Format==D3DFMT_A1R5G5B5?2:4);
    if(a.Format>=D3DFMT_DXT1 && a.Format<=D3DFMT_DXT5){
        rows=(rows+3)/4;stride=((a.Width+3)/4)*(a.Format==D3DFMT_DXT1?8:16);
    }
    unsigned h=0;
    if(stride<=UINT(r.Pitch)&&r.Pitch>0){
        h=2166136261u;
        for(UINT i=0;i<rows;i++)h=fp((char*)r.pBits+i*r.Pitch,stride,h);
    }
    tex->UnlockRect(0);
    return h;
}
