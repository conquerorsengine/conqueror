// The fragment stage of the programs drawn with Include/TAARegionVertex.glsl: does the pixel lie in a region between two runs, which another program draws?
flat in uint v_RegionBits;
bool CQ_OtherRegion()
{
    return ((v_RegionBits >> uint((int(gl_FragCoord.x) / 16) & 7)) & 1u) == 0u;
}
