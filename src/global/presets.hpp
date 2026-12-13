enum Kind { Paint, Steel, Panel, Sand, Rubble, Track };
struct Sample {unsigned id; Kind kind; float scale,contrast,spec;};
static const Sample samples[]={
    {0x30e8588f,Paint,1.65f,.95f,.085f},{0x38929142,Steel,1.1f,.83f,.07f},
    {0x9503b767,Paint,1.65f,.95f,.085f},{0x9855545c,Steel,1.1f,.83f,.07f},
    {0x2a5b5490,Paint,1.1f,.82f,.07f},{0x61501ae5,Track,.72f,.87f,.035f},
    {0xa2feac3b,Track,.65f,.80f,.035f},{0x43cecb83,Track,.78f,.92f,.035f},
    {0x192aabb9,Track,.65f,.8f,.035f},{0x3c5e43a6,Track,.68f,.78f,.05f},
    {0x0632d475,Sand,2.6f,1.04f,.024f},{0x8b78611b,Rubble,2.8f,1.12f,.04f},
    {0xc94492e2,Sand,2.4f,1.15f,.025f},{0xc26ac39d,Sand,2.5f,1.15f,.022f},
    {0xeb39185c,Sand,2.6f,1.15f,.028f},{0x14881c02,Rubble,1.5f,1.03f,.052f},
    {0xca3c1f4e,Rubble,1.4f,.95f,.04f},{0xe401ffb4,Rubble,1.6f,.9f,.035f},
    {0x559464d9,Paint,1,.96f,.08f},{0x16adbb46,Paint,.72f,.8f,.04f},
    {0xfe7d2201,Paint,1,.97f,.085f},{0x4475ad8e,Steel,1,.92f,.07f},
    {0xd4fd11cd,Steel,1.15f,.88f,.055f},{0xc2119a0d,Steel,.95f,.93f,.09f},
    {0x333adbea,Steel,1,.93f,.065f},{0x98f4bdb6,Steel,1,.90f,.064f},
    {0x32526161,Paint,1.3f,1,.075f},{0x1e316c31,Steel,1.5f,.85f,.07f},
    {0x373f3542,Steel,1.3f,.9f,.06f},{0x35ea0d60,Panel,1.4f,.85f,.058f},
    {0x5859b8af,Panel,1.45f,1.12f,.1f},{0x92369bb5,Panel,1.45f,1.1f,.096f},
    {0xbe1b00ef,Panel,.94f,1.05f,.087f},{0xd5fdd0b6,Panel,1.f,1.08f,.09f},
    {0x7f620491,Panel,1.f,.98f,.07f},{0x9c8720c2,Panel,.84f,.94f,.06f},
    {0x4236f672,Panel,.75f,.9f,.07f},{0x7f45b516,Panel,.75f,.9f,.07f},
    {0x70654660,Panel,.77f,.92f,.07f},{0xb15a27a1,Panel,.53f,.84f,.06f}
};
