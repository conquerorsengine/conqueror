// The draws over 16x16 pixel regions: bit k of bits (at most eight) is region k of a row's eight. Two rectangles draw them: the first run of regions, and what reaches from the second run to
// the last one. left: the first region, right: the one behind the last, 0 without any.
// Written without findLSB / findMSB: OpenGL ES 3.0, WebGL 2 and OpenGL 3.3 have neither
int CQ_FirstBit(uint bits) { return int(log2(float(max(bits & (~bits + 1u), 1u))) + 0.5); }
void CQ_RegionRun(uint bits, bool second, out int left, out int right)
{
    left = CQ_FirstBit(bits);
    right = bits == 0u ? 0 : left + CQ_FirstBit(~(bits >> uint(left)));
    if (second)
    {
        uint rest = bits & ~((1u << uint(right)) - 1u);
        left = CQ_FirstBit(rest);
        right = rest == 0u ? 0 : int(floor(log2(float(rest) + 0.5))) + 1;   // (log2(0.5) a little below -1 would give -1)
    }
}
