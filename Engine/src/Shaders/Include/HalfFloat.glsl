// A colour as the nearest half float. Graphics cards may cut the rest off when a shader writes into a 16 bit float target (radeonsi does, Direct3D always): the
// value stored is up to a thousandth too dark. In a history that adds up from frame to frame the loss adds up too: with a standing camera TAA was half a level
// darker than SSAA in flat places, FSR AA 0.8 levels after a second and 1.7 after eight. The result has no digits a half float cannot hold: writing it changes nothing
#ifndef CQ_HALF_FLOAT
#define CQ_HALF_FLOAT
vec3 NearestHalf(vec3 colour)
{
    // half of the last digit (2^-11 of the number's power of two), then the digits below it cut off (the 13 a half float has less)
    vec3 up = colour + uintBitsToFloat(floatBitsToUint(colour) & uvec3(0x7F800000u)) * (1.0 / 2048.0);
    return uintBitsToFloat(floatBitsToUint(up) & uvec3(0xFFFFE000u));
}
#endif
