HRESULT STDMETHODCALLTYPE TestCooperativeLevel() override { return dev->TestCooperativeLevel(); }
UINT STDMETHODCALLTYPE GetAvailableTextureMem() override { return dev->GetAvailableTextureMem(); }
HRESULT STDMETHODCALLTYPE EvictManagedResources() override { return dev->EvictManagedResources(); }
HRESULT STDMETHODCALLTYPE GetDirect3D(IDirect3D9** ppD3D9) override { return dev->GetDirect3D(ppD3D9); }
HRESULT STDMETHODCALLTYPE GetDeviceCaps(D3DCAPS9* pCaps) override { return dev->GetDeviceCaps(pCaps); }
HRESULT STDMETHODCALLTYPE GetDisplayMode(UINT iSwapChain,D3DDISPLAYMODE* pMode) override { return dev->GetDisplayMode(iSwapChain,pMode); }
HRESULT STDMETHODCALLTYPE GetCreationParameters(D3DDEVICE_CREATION_PARAMETERS *pParameters) override { return dev->GetCreationParameters(pParameters); }
HRESULT STDMETHODCALLTYPE SetCursorProperties(UINT XHotSpot,UINT YHotSpot,IDirect3DSurface9* pCursorBitmap) override { return dev->SetCursorProperties(XHotSpot,YHotSpot,pCursorBitmap); }
void STDMETHODCALLTYPE SetCursorPosition(int X,int Y,DWORD Flags) override { return dev->SetCursorPosition(X,Y,Flags); }
BOOL STDMETHODCALLTYPE ShowCursor(BOOL bShow) override { return dev->ShowCursor(bShow); }
HRESULT STDMETHODCALLTYPE CreateAdditionalSwapChain(D3DPRESENT_PARAMETERS* pPresentationParameters,IDirect3DSwapChain9** pSwapChain) override { return dev->CreateAdditionalSwapChain(pPresentationParameters,pSwapChain); }
HRESULT STDMETHODCALLTYPE GetSwapChain(UINT iSwapChain,IDirect3DSwapChain9** pSwapChain) override { return dev->GetSwapChain(iSwapChain,pSwapChain); }
UINT STDMETHODCALLTYPE GetNumberOfSwapChains() override { return dev->GetNumberOfSwapChains(); }
HRESULT STDMETHODCALLTYPE Reset(D3DPRESENT_PARAMETERS* pPresentationParameters) override { stats.reset(); limiter.reset(); fx.reset(); return dev->Reset(pPresentationParameters); }
HRESULT STDMETHODCALLTYPE Present(CONST RECT* pSourceRect,CONST RECT* pDestRect,HWND hDestWindowOverride,CONST RGNDATA* pDirtyRegion) override { fx.present();
    limiter.pace();
    HRESULT status=dev->Present(pSourceRect,pDestRect,hDestWindowOverride,pDirtyRegion);
    if(status==D3D_OK)stats.presented();else{limiter.reset();stats.reset();}
    return status;
}
HRESULT STDMETHODCALLTYPE GetBackBuffer(UINT iSwapChain,UINT iBackBuffer,D3DBACKBUFFER_TYPE Type,IDirect3DSurface9** ppBackBuffer) override { return dev->GetBackBuffer(iSwapChain,iBackBuffer,Type,ppBackBuffer); }
HRESULT STDMETHODCALLTYPE GetRasterStatus(UINT iSwapChain,D3DRASTER_STATUS* pRasterStatus) override { return dev->GetRasterStatus(iSwapChain,pRasterStatus); }
HRESULT STDMETHODCALLTYPE SetDialogBoxMode(BOOL bEnableDialogs) override { return dev->SetDialogBoxMode(bEnableDialogs); }
void STDMETHODCALLTYPE SetGammaRamp(UINT iSwapChain,DWORD Flags,CONST D3DGAMMARAMP* pRamp) override { return dev->SetGammaRamp(iSwapChain,Flags,pRamp); }
void STDMETHODCALLTYPE GetGammaRamp(UINT iSwapChain,D3DGAMMARAMP* pRamp) override { return dev->GetGammaRamp(iSwapChain,pRamp); }
HRESULT STDMETHODCALLTYPE CreateTexture(UINT Width,UINT Height,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DTexture9** ppTexture,HANDLE* pSharedHandle) override { return dev->CreateTexture(Width,Height,Levels,Usage,Format,Pool,ppTexture,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateVolumeTexture(UINT Width,UINT Height,UINT Depth,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DVolumeTexture9** ppVolumeTexture,HANDLE* pSharedHandle) override { return dev->CreateVolumeTexture(Width,Height,Depth,Levels,Usage,Format,Pool,ppVolumeTexture,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateCubeTexture(UINT EdgeLength,UINT Levels,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DCubeTexture9** ppCubeTexture,HANDLE* pSharedHandle) override { return dev->CreateCubeTexture(EdgeLength,Levels,Usage,Format,Pool,ppCubeTexture,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateVertexBuffer(UINT Length,DWORD Usage,DWORD FVF,D3DPOOL Pool,IDirect3DVertexBuffer9** ppVertexBuffer,HANDLE* pSharedHandle) override { return dev->CreateVertexBuffer(Length,Usage,FVF,Pool,ppVertexBuffer,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateIndexBuffer(UINT Length,DWORD Usage,D3DFORMAT Format,D3DPOOL Pool,IDirect3DIndexBuffer9** ppIndexBuffer,HANDLE* pSharedHandle) override { return dev->CreateIndexBuffer(Length,Usage,Format,Pool,ppIndexBuffer,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateRenderTarget(UINT Width,UINT Height,D3DFORMAT Format,D3DMULTISAMPLE_TYPE MultiSample,DWORD MultisampleQuality,BOOL Lockable,IDirect3DSurface9** ppSurface,HANDLE* pSharedHandle) override { return dev->CreateRenderTarget(Width,Height,Format,MultiSample,MultisampleQuality,Lockable,ppSurface,pSharedHandle); }
HRESULT STDMETHODCALLTYPE CreateDepthStencilSurface(UINT Width,UINT Height,D3DFORMAT Format,D3DMULTISAMPLE_TYPE MultiSample,DWORD MultisampleQuality,BOOL Discard,IDirect3DSurface9** ppSurface,HANDLE* pSharedHandle) override { return dev->CreateDepthStencilSurface(Width,Height,Format,MultiSample,MultisampleQuality,Discard,ppSurface,pSharedHandle); }
HRESULT STDMETHODCALLTYPE UpdateSurface(IDirect3DSurface9* pSourceSurface,CONST RECT* pSourceRect,IDirect3DSurface9* pDestinationSurface,CONST POINT* pDestPoint) override { return dev->UpdateSurface(pSourceSurface,pSourceRect,pDestinationSurface,pDestPoint); }
HRESULT STDMETHODCALLTYPE UpdateTexture(IDirect3DBaseTexture9* pSourceTexture,IDirect3DBaseTexture9* pDestinationTexture) override { return dev->UpdateTexture(pSourceTexture,pDestinationTexture); }
HRESULT STDMETHODCALLTYPE GetRenderTargetData(IDirect3DSurface9* pRenderTarget,IDirect3DSurface9* pDestSurface) override { return dev->GetRenderTargetData(pRenderTarget,pDestSurface); }
HRESULT STDMETHODCALLTYPE GetFrontBufferData(UINT iSwapChain,IDirect3DSurface9* pDestSurface) override { return dev->GetFrontBufferData(iSwapChain,pDestSurface); }
HRESULT STDMETHODCALLTYPE StretchRect(IDirect3DSurface9* pSourceSurface,CONST RECT* pSourceRect,IDirect3DSurface9* pDestSurface,CONST RECT* pDestRect,D3DTEXTUREFILTERTYPE Filter) override { return dev->StretchRect(pSourceSurface,pSourceRect,pDestSurface,pDestRect,Filter); }
HRESULT STDMETHODCALLTYPE ColorFill(IDirect3DSurface9* pSurface,CONST RECT* pRect,D3DCOLOR color) override { return dev->ColorFill(pSurface,pRect,color); }
HRESULT STDMETHODCALLTYPE CreateOffscreenPlainSurface(UINT Width,UINT Height,D3DFORMAT Format,D3DPOOL Pool,IDirect3DSurface9** ppSurface,HANDLE* pSharedHandle) override { return dev->CreateOffscreenPlainSurface(Width,Height,Format,Pool,ppSurface,pSharedHandle); }
HRESULT STDMETHODCALLTYPE SetRenderTarget(DWORD RenderTargetIndex,IDirect3DSurface9* pRenderTarget) override { return dev->SetRenderTarget(RenderTargetIndex,pRenderTarget); }
HRESULT STDMETHODCALLTYPE GetRenderTarget(DWORD RenderTargetIndex,IDirect3DSurface9** ppRenderTarget) override { return dev->GetRenderTarget(RenderTargetIndex,ppRenderTarget); }
HRESULT STDMETHODCALLTYPE SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil) override { return dev->SetDepthStencilSurface(pNewZStencil); }
HRESULT STDMETHODCALLTYPE GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface) override { return dev->GetDepthStencilSurface(ppZStencilSurface); }
HRESULT STDMETHODCALLTYPE BeginScene() override { return dev->BeginScene(); }
HRESULT STDMETHODCALLTYPE EndScene() override { return dev->EndScene(); }
HRESULT STDMETHODCALLTYPE Clear(DWORD Count,CONST D3DRECT* pRects,DWORD Flags,D3DCOLOR Color,float Z,DWORD Stencil) override { HRESULT hr=dev->Clear(Count,pRects,Flags,Color,Z,Stencil); if(SUCCEEDED(hr) && (Flags&D3DCLEAR_ZBUFFER)) fx.depth.cleared(Count,pRects,Z); return hr; }
HRESULT STDMETHODCALLTYPE SetTransform(D3DTRANSFORMSTATETYPE State,CONST D3DMATRIX* pMatrix) override { return dev->SetTransform(State,pMatrix); }
HRESULT STDMETHODCALLTYPE GetTransform(D3DTRANSFORMSTATETYPE State,D3DMATRIX* pMatrix) override { return dev->GetTransform(State,pMatrix); }
HRESULT STDMETHODCALLTYPE MultiplyTransform(D3DTRANSFORMSTATETYPE val0,CONST D3DMATRIX* val1) override { return dev->MultiplyTransform(val0,val1); }
HRESULT STDMETHODCALLTYPE SetViewport(CONST D3DVIEWPORT9* pViewport) override { return dev->SetViewport(pViewport); }
HRESULT STDMETHODCALLTYPE GetViewport(D3DVIEWPORT9* pViewport) override { return dev->GetViewport(pViewport); }
HRESULT STDMETHODCALLTYPE SetMaterial(CONST D3DMATERIAL9* pMaterial) override { return dev->SetMaterial(pMaterial); }
HRESULT STDMETHODCALLTYPE GetMaterial(D3DMATERIAL9* pMaterial) override { return dev->GetMaterial(pMaterial); }
HRESULT STDMETHODCALLTYPE SetLight(DWORD Index,CONST D3DLIGHT9* val1) override { return dev->SetLight(Index,val1); }
HRESULT STDMETHODCALLTYPE GetLight(DWORD Index,D3DLIGHT9* val1) override { return dev->GetLight(Index,val1); }
HRESULT STDMETHODCALLTYPE LightEnable(DWORD Index,BOOL Enable) override { return dev->LightEnable(Index,Enable); }
HRESULT STDMETHODCALLTYPE GetLightEnable(DWORD Index,BOOL* pEnable) override { return dev->GetLightEnable(Index,pEnable); }
HRESULT STDMETHODCALLTYPE SetClipPlane(DWORD Index,CONST float* pPlane) override { return dev->SetClipPlane(Index,pPlane); }
HRESULT STDMETHODCALLTYPE GetClipPlane(DWORD Index,float* pPlane) override { return dev->GetClipPlane(Index,pPlane); }
HRESULT STDMETHODCALLTYPE SetRenderState(D3DRENDERSTATETYPE State,DWORD Value) override { HRESULT hr=dev->SetRenderState(State,Value); if(SUCCEEDED(hr)) fx.state(State,Value); return hr; }
HRESULT STDMETHODCALLTYPE GetRenderState(D3DRENDERSTATETYPE State,DWORD* pValue) override { return dev->GetRenderState(State,pValue); }
HRESULT STDMETHODCALLTYPE CreateStateBlock(D3DSTATEBLOCKTYPE Type,IDirect3DStateBlock9** ppSB) override { return dev->CreateStateBlock(Type,ppSB); }
HRESULT STDMETHODCALLTYPE BeginStateBlock() override { return dev->BeginStateBlock(); }
HRESULT STDMETHODCALLTYPE EndStateBlock(IDirect3DStateBlock9** ppSB) override { return dev->EndStateBlock(ppSB); }
HRESULT STDMETHODCALLTYPE SetClipStatus(CONST D3DCLIPSTATUS9* pClipStatus) override { return dev->SetClipStatus(pClipStatus); }
HRESULT STDMETHODCALLTYPE GetClipStatus(D3DCLIPSTATUS9* pClipStatus) override { return dev->GetClipStatus(pClipStatus); }
HRESULT STDMETHODCALLTYPE GetTexture(DWORD Stage,IDirect3DBaseTexture9** ppTexture) override { return dev->GetTexture(Stage,ppTexture); }
HRESULT STDMETHODCALLTYPE SetTexture(DWORD Stage,IDirect3DBaseTexture9* pTexture) override { return dev->SetTexture(Stage,pTexture); }
HRESULT STDMETHODCALLTYPE GetTextureStageState(DWORD Stage,D3DTEXTURESTAGESTATETYPE Type,DWORD* pValue) override { return dev->GetTextureStageState(Stage,Type,pValue); }
HRESULT STDMETHODCALLTYPE SetTextureStageState(DWORD Stage,D3DTEXTURESTAGESTATETYPE Type,DWORD Value) override { return dev->SetTextureStageState(Stage,Type,Value); }
HRESULT STDMETHODCALLTYPE GetSamplerState(DWORD Sampler,D3DSAMPLERSTATETYPE Type,DWORD* pValue) override { return dev->GetSamplerState(Sampler,Type,pValue); }
HRESULT STDMETHODCALLTYPE SetSamplerState(DWORD Sampler,D3DSAMPLERSTATETYPE Type,DWORD Value) override { return dev->SetSamplerState(Sampler,Type,Value); }
HRESULT STDMETHODCALLTYPE ValidateDevice(DWORD* pNumPasses) override { return dev->ValidateDevice(pNumPasses); }
HRESULT STDMETHODCALLTYPE SetPaletteEntries(UINT PaletteNumber,CONST PALETTEENTRY* pEntries) override { return dev->SetPaletteEntries(PaletteNumber,pEntries); }
HRESULT STDMETHODCALLTYPE GetPaletteEntries(UINT PaletteNumber,PALETTEENTRY* pEntries) override { return dev->GetPaletteEntries(PaletteNumber,pEntries); }
HRESULT STDMETHODCALLTYPE SetCurrentTexturePalette(UINT PaletteNumber) override { return dev->SetCurrentTexturePalette(PaletteNumber); }
HRESULT STDMETHODCALLTYPE GetCurrentTexturePalette(UINT *PaletteNumber) override { return dev->GetCurrentTexturePalette(PaletteNumber); }
HRESULT STDMETHODCALLTYPE SetScissorRect(CONST RECT* pRect) override { return dev->SetScissorRect(pRect); }
HRESULT STDMETHODCALLTYPE GetScissorRect(RECT* pRect) override { return dev->GetScissorRect(pRect); }
HRESULT STDMETHODCALLTYPE SetSoftwareVertexProcessing(BOOL bSoftware) override { return dev->SetSoftwareVertexProcessing(bSoftware); }
BOOL STDMETHODCALLTYPE GetSoftwareVertexProcessing() override { return dev->GetSoftwareVertexProcessing(); }
HRESULT STDMETHODCALLTYPE SetNPatchMode(float nSegments) override { return dev->SetNPatchMode(nSegments); }
float STDMETHODCALLTYPE GetNPatchMode() override { return dev->GetNPatchMode(); }
HRESULT STDMETHODCALLTYPE DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType,UINT StartVertex,UINT PrimitiveCount) override { return fx.draw("DrawPrimitive",PrimitiveType,PrimitiveCount,[&](){ return dev->DrawPrimitive(PrimitiveType,StartVertex,PrimitiveCount); }); }
HRESULT STDMETHODCALLTYPE DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType,INT BaseVertexIndex,UINT MinVertexIndex,UINT NumVertices,UINT startIndex,UINT primCount) override { HRESULT status=fx.draw("DrawIndexedPrimitive",PrimitiveType,primCount,[&](){ return dev->DrawIndexedPrimitive(PrimitiveType,BaseVertexIndex,MinVertexIndex,NumVertices,startIndex,primCount); }); if(SUCCEEDED(status)) badges.show(dev,fx,PrimitiveType,BaseVertexIndex,MinVertexIndex,NumVertices,startIndex,primCount); return status; }
HRESULT STDMETHODCALLTYPE DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType,UINT PrimitiveCount,CONST void* pVertexStreamZeroData,UINT VertexStreamZeroStride) override { return fx.draw("DrawPrimitiveUP",PrimitiveType,PrimitiveCount,[&](){ return dev->DrawPrimitiveUP(PrimitiveType,PrimitiveCount,pVertexStreamZeroData,VertexStreamZeroStride); }); }
HRESULT STDMETHODCALLTYPE DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType,UINT MinVertexIndex,UINT NumVertices,UINT PrimitiveCount,CONST void* pIndexData,D3DFORMAT IndexDataFormat,CONST void* pVertexStreamZeroData,UINT VertexStreamZeroStride) override { return fx.draw("DrawIndexedPrimitiveUP",PrimitiveType,PrimitiveCount,[&](){ return dev->DrawIndexedPrimitiveUP(PrimitiveType,MinVertexIndex,NumVertices,PrimitiveCount,pIndexData,IndexDataFormat,pVertexStreamZeroData,VertexStreamZeroStride); }); }
HRESULT STDMETHODCALLTYPE ProcessVertices(UINT SrcStartIndex,UINT DestIndex,UINT VertexCount,IDirect3DVertexBuffer9* pDestBuffer,IDirect3DVertexDeclaration9* pVertexDecl,DWORD Flags) override { return dev->ProcessVertices(SrcStartIndex,DestIndex,VertexCount,pDestBuffer,pVertexDecl,Flags); }
HRESULT STDMETHODCALLTYPE CreateVertexDeclaration(CONST D3DVERTEXELEMENT9* pVertexElements,IDirect3DVertexDeclaration9** ppDecl) override { return dev->CreateVertexDeclaration(pVertexElements,ppDecl); }
HRESULT STDMETHODCALLTYPE SetVertexDeclaration(IDirect3DVertexDeclaration9* pDecl) override { return dev->SetVertexDeclaration(pDecl); }
HRESULT STDMETHODCALLTYPE GetVertexDeclaration(IDirect3DVertexDeclaration9** ppDecl) override { return dev->GetVertexDeclaration(ppDecl); }
HRESULT STDMETHODCALLTYPE SetFVF(DWORD FVF) override { return dev->SetFVF(FVF); }
HRESULT STDMETHODCALLTYPE GetFVF(DWORD* pFVF) override { return dev->GetFVF(pFVF); }
HRESULT STDMETHODCALLTYPE CreateVertexShader(CONST DWORD* pFunction,IDirect3DVertexShader9** ppShader) override { return dev->CreateVertexShader(pFunction,ppShader); }
HRESULT STDMETHODCALLTYPE SetVertexShader(IDirect3DVertexShader9* pShader) override { return dev->SetVertexShader(pShader); }
HRESULT STDMETHODCALLTYPE GetVertexShader(IDirect3DVertexShader9** ppShader) override { return dev->GetVertexShader(ppShader); }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantF(UINT StartRegister,CONST float* pConstantData,UINT Vector4fCount) override { return dev->SetVertexShaderConstantF(StartRegister,pConstantData,Vector4fCount); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantF(UINT StartRegister,float* pConstantData,UINT Vector4fCount) override { return dev->GetVertexShaderConstantF(StartRegister,pConstantData,Vector4fCount); }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantI(UINT StartRegister,CONST int* pConstantData,UINT Vector4iCount) override { return dev->SetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantI(UINT StartRegister,int* pConstantData,UINT Vector4iCount) override { return dev->GetVertexShaderConstantI(StartRegister,pConstantData,Vector4iCount); }
HRESULT STDMETHODCALLTYPE SetVertexShaderConstantB(UINT StartRegister,CONST BOOL* pConstantData,UINT  BoolCount) override { return dev->SetVertexShaderConstantB(StartRegister,pConstantData,BoolCount); }
HRESULT STDMETHODCALLTYPE GetVertexShaderConstantB(UINT StartRegister,BOOL* pConstantData,UINT BoolCount) override { return dev->GetVertexShaderConstantB(StartRegister,pConstantData,BoolCount); }
HRESULT STDMETHODCALLTYPE SetStreamSource(UINT StreamNumber,IDirect3DVertexBuffer9* pStreamData,UINT OffsetInBytes,UINT Stride) override { return dev->SetStreamSource(StreamNumber,pStreamData,OffsetInBytes,Stride); }
HRESULT STDMETHODCALLTYPE GetStreamSource(UINT StreamNumber,IDirect3DVertexBuffer9** ppStreamData,UINT* pOffsetInBytes,UINT* pStride) override { return dev->GetStreamSource(StreamNumber,ppStreamData,pOffsetInBytes,pStride); }
HRESULT STDMETHODCALLTYPE SetStreamSourceFreq(UINT StreamNumber,UINT Setting) override { return dev->SetStreamSourceFreq(StreamNumber,Setting); }
HRESULT STDMETHODCALLTYPE GetStreamSourceFreq(UINT StreamNumber,UINT* pSetting) override { return dev->GetStreamSourceFreq(StreamNumber,pSetting); }
HRESULT STDMETHODCALLTYPE SetIndices(IDirect3DIndexBuffer9* pIndexData) override { return dev->SetIndices(pIndexData); }
HRESULT STDMETHODCALLTYPE GetIndices(IDirect3DIndexBuffer9** ppIndexData) override { return dev->GetIndices(ppIndexData); }
HRESULT STDMETHODCALLTYPE CreatePixelShader(CONST DWORD* pFunction,IDirect3DPixelShader9** ppShader) override { return dev->CreatePixelShader(pFunction,ppShader); }
HRESULT STDMETHODCALLTYPE SetPixelShader(IDirect3DPixelShader9* pShader) override { return dev->SetPixelShader(pShader); }
HRESULT STDMETHODCALLTYPE GetPixelShader(IDirect3DPixelShader9** ppShader) override { return dev->GetPixelShader(ppShader); }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantF(UINT StartRegister,CONST float* pConstantData,UINT Vector4fCount) override { return dev->SetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantF(UINT StartRegister,float* pConstantData,UINT Vector4fCount) override { return dev->GetPixelShaderConstantF(StartRegister,pConstantData,Vector4fCount); }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantI(UINT StartRegister,CONST int* pConstantData,UINT Vector4iCount) override { return dev->SetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantI(UINT StartRegister,int* pConstantData,UINT Vector4iCount) override { return dev->GetPixelShaderConstantI(StartRegister,pConstantData,Vector4iCount); }
HRESULT STDMETHODCALLTYPE SetPixelShaderConstantB(UINT StartRegister,CONST BOOL* pConstantData,UINT  BoolCount) override { return dev->SetPixelShaderConstantB(StartRegister,pConstantData,BoolCount); }
HRESULT STDMETHODCALLTYPE GetPixelShaderConstantB(UINT StartRegister,BOOL* pConstantData,UINT BoolCount) override { return dev->GetPixelShaderConstantB(StartRegister,pConstantData,BoolCount); }
HRESULT STDMETHODCALLTYPE DrawRectPatch(UINT Handle,CONST float* pNumSegs,CONST D3DRECTPATCH_INFO* pRectPatchInfo) override { return dev->DrawRectPatch(Handle,pNumSegs,pRectPatchInfo); }
HRESULT STDMETHODCALLTYPE DrawTriPatch(UINT Handle,CONST float* pNumSegs,CONST D3DTRIPATCH_INFO* pTriPatchInfo) override { return dev->DrawTriPatch(Handle,pNumSegs,pTriPatchInfo); }
HRESULT STDMETHODCALLTYPE DeletePatch(UINT Handle) override { return dev->DeletePatch(Handle); }
HRESULT STDMETHODCALLTYPE CreateQuery(D3DQUERYTYPE Type,IDirect3DQuery9** ppQuery) override { return dev->CreateQuery(Type,ppQuery); }
