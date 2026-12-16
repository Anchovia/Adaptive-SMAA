// SMAA T2x-R with its resolve inside the neighborhood blending pass (built with SMAA_REPROJECTION 1).
// SMAA's T2x-R writes the spatial frame (with the packed velocity alpha) to a history texture and resolves it in a
// second full-screen pass against the previous spatial frame. Here the neighborhood pass writes the same spatial frame
// to the history (SV_TARGET1) and the resolved colour to the output (SV_TARGET0); the resolve reads this frame's colour
// as it would come back from the RGBA8 sRGB history texture, so the arithmetic is that of SMAAResolvePS.
#include "SMAAWrapper.hlsl"

float3 FusedLinearToSRGB(float3 c) {
    c = saturate(c);
    return lerp(1.055 * pow(c, 1.0 / 2.4) - 0.055, 12.92 * c, step(c, 0.0031308));
}
float3 FusedSRGBToLinear(float3 c) {
    return lerp(pow((c + 0.055) / 1.055, 2.4), c / 12.92, step(c, 0.04045));
}
// RGBA8_UNORM_SRGB history round trip as the GPU does it, measured with Tools/Validation/srgb_rounding_probe.cpp on the
// RTX 3060 Ti (Tools/Validation/srgb_rounding_rtx3060ti.txt; 2^24 random writes predicted without error). Threshold k is
// the smallest float the render target stores as code k+1; decode k is the float a shader reads back for code k. Both
// differ from the exact sRGB curve (the GPU rounds with reduced precision), so another GPU may need its own tables.
static const uint FusedColorThreshold[255] = {
    0x39000000, 0x39e00000, 0x3a400000, 0x3a880000, 0x3ab00000, 0x3ad80000, 0x3b000000, 0x3b140000, 0x3b280000, 0x3b3c0000, 0x3b500000, 0x3b680000,
    0x3b7c0000, 0x3b8a0000, 0x3b960000, 0x3ba40000, 0x3bb00000, 0x3bc00000, 0x3bce0000, 0x3bdc0000, 0x3bec0000, 0x3bfe0000, 0x3c080000, 0x3c110000,
    0x3c1a0000, 0x3c240000, 0x3c2e0000, 0x3c380000, 0x3c440000, 0x3c500000, 0x3c5a0000, 0x3c660000, 0x3c740000, 0x3c800000, 0x3c860000, 0x3c8d0000,
    0x3c940000, 0x3c9b0000, 0x3ca20000, 0x3caa0000, 0x3cb20000, 0x3cba0000, 0x3cc20000, 0x3cca0000, 0x3cd20000, 0x3cdc0000, 0x3ce40000, 0x3cee0000,
    0x3cf60000, 0x3d000000, 0x3d050000, 0x3d0a0000, 0x3d0f0000, 0x3d140000, 0x3d1a0000, 0x3d1f0000, 0x3d250000, 0x3d2a0000, 0x3d300000, 0x3d360000,
    0x3d3c0000, 0x3d420000, 0x3d480000, 0x3d4f0000, 0x3d550000, 0x3d5c0000, 0x3d620000, 0x3d6a0000, 0x3d700000, 0x3d780000, 0x3d7e0000, 0x3d830000,
    0x3d868000, 0x3d8a0000, 0x3d8e0000, 0x3d920000, 0x3d960000, 0x3d9a0000, 0x3d9e0000, 0x3da20000, 0x3da60000, 0x3dab0000, 0x3daf0000, 0x3db30000,
    0x3db80000, 0x3dbc0000, 0x3dc10000, 0x3dc58000, 0x3dca0000, 0x3dcf0000, 0x3dd40000, 0x3dd90000, 0x3dde0000, 0x3de30000, 0x3de80000, 0x3ded0000,
    0x3df20000, 0x3df80000, 0x3dfd0000, 0x3e010000, 0x3e040000, 0x3e068000, 0x3e098000, 0x3e0c8000, 0x3e0f0000, 0x3e120000, 0x3e150000, 0x3e180000,
    0x3e1b0000, 0x3e1e0000, 0x3e210000, 0x3e248000, 0x3e278000, 0x3e2b0000, 0x3e2e0000, 0x3e310000, 0x3e348000, 0x3e380000, 0x3e3b0000, 0x3e3e8000,
    0x3e420000, 0x3e458000, 0x3e490000, 0x3e4c8000, 0x3e500000, 0x3e540000, 0x3e578000, 0x3e5b0000, 0x3e5f0000, 0x3e630000, 0x3e668000, 0x3e6a0000,
    0x3e6e0000, 0x3e720000, 0x3e760000, 0x3e7a0000, 0x3e7e0000, 0x3e810000, 0x3e830000, 0x3e854000, 0x3e878000, 0x3e898000, 0x3e8b8000, 0x3e8d8000,
    0x3e900000, 0x3e920000, 0x3e944000, 0x3e968000, 0x3e98c000, 0x3e9b0000, 0x3e9d8000, 0x3e9f8000, 0x3ea20000, 0x3ea48000, 0x3ea68000, 0x3ea90000,
    0x3eab8000, 0x3eae0000, 0x3eb08000, 0x3eb28000, 0x3eb50000, 0x3eb78000, 0x3eba0000, 0x3ebd0000, 0x3ebf8000, 0x3ec20000, 0x3ec48000, 0x3ec70000,
    0x3eca0000, 0x3ecc8000, 0x3ecf0000, 0x3ed20000, 0x3ed48000, 0x3ed78000, 0x3eda0000, 0x3edd0000, 0x3edf8000, 0x3ee28000, 0x3ee58000, 0x3ee80000,
    0x3eeb0000, 0x3eee0000, 0x3ef10000, 0x3ef40000, 0x3ef70000, 0x3efa0000, 0x3efd0000, 0x3f000000, 0x3f017000, 0x3f02f000, 0x3f04b000, 0x3f063000,
    0x3f07b000, 0x3f097000, 0x3f0af000, 0x3f0c7000, 0x3f0e3000, 0x3f0fb000, 0x3f117000, 0x3f12f000, 0x3f14b000, 0x3f167000, 0x3f17f000, 0x3f19b000,
    0x3f1b7000, 0x3f1d3000, 0x3f1ef000, 0x3f207000, 0x3f227000, 0x3f23f000, 0x3f25f000, 0x3f27b000, 0x3f297000, 0x3f2b3000, 0x3f2cf000, 0x3f2ef000,
    0x3f30b000, 0x3f327000, 0x3f347000, 0x3f367000, 0x3f383000, 0x3f39f000, 0x3f3bf000, 0x3f3df000, 0x3f3ff000, 0x3f41b000, 0x3f43b000, 0x3f457000,
    0x3f477000, 0x3f497000, 0x3f4b7000, 0x3f4d7000, 0x3f4f7000, 0x3f517000, 0x3f53b000, 0x3f55b000, 0x3f57f000, 0x3f59f000, 0x3f5bf000, 0x3f5df000,
    0x3f5ff000, 0x3f627000, 0x3f647000, 0x3f667000, 0x3f68b000, 0x3f6af000, 0x3f6cf000, 0x3f6f3000, 0x3f717000, 0x3f737000, 0x3f75f000, 0x3f77f000,
    0x3f7a7000, 0x3f7c7000, 0x3f7ef000
};
static const uint FusedAlphaThreshold[255] = {
    0x3b010000, 0x3bc10000, 0x3c20c000, 0x3c610000, 0x3c90a000, 0x3cb0c000, 0x3cd0e000, 0x3cf10000, 0x3d08a000, 0x3d18a000, 0x3d28c000, 0x3d38c000,
    0x3d48e000, 0x3d58e000, 0x3d690000, 0x3d790000, 0x3d84a000, 0x3d8ca000, 0x3d94a000, 0x3d9ca000, 0x3da4c000, 0x3dacc000, 0x3db4c000, 0x3dbcc000,
    0x3dc4e000, 0x3dcce000, 0x3dd4e000, 0x3ddce000, 0x3de50000, 0x3ded0000, 0x3df50000, 0x3dfd0000, 0x3e02a000, 0x3e06a000, 0x3e0aa000, 0x3e0ea000,
    0x3e12a000, 0x3e16a000, 0x3e1aa000, 0x3e1ea000, 0x3e22c000, 0x3e26c000, 0x3e2ac000, 0x3e2ec000, 0x3e32c000, 0x3e36c000, 0x3e3ac000, 0x3e3ec000,
    0x3e42e000, 0x3e46e000, 0x3e4ae000, 0x3e4ee000, 0x3e52e000, 0x3e56e000, 0x3e5ae000, 0x3e5ee000, 0x3e630000, 0x3e670000, 0x3e6b0000, 0x3e6f0000,
    0x3e730000, 0x3e770000, 0x3e7b0000, 0x3e7f0000, 0x3e81a000, 0x3e83a000, 0x3e85a000, 0x3e87a000, 0x3e89a000, 0x3e8ba000, 0x3e8da000, 0x3e8fa000,
    0x3e91a000, 0x3e93a000, 0x3e95a000, 0x3e97a000, 0x3e99a000, 0x3e9ba000, 0x3e9da000, 0x3e9fa000, 0x3ea1c000, 0x3ea3c000, 0x3ea5c000, 0x3ea7c000,
    0x3ea9c000, 0x3eabc000, 0x3eadc000, 0x3eafc000, 0x3eb1c000, 0x3eb3c000, 0x3eb5c000, 0x3eb7c000, 0x3eb9c000, 0x3ebbc000, 0x3ebdc000, 0x3ebfc000,
    0x3ec1e000, 0x3ec3e000, 0x3ec5e000, 0x3ec7e000, 0x3ec9e000, 0x3ecbe000, 0x3ecde000, 0x3ecfe000, 0x3ed1e000, 0x3ed3e000, 0x3ed5e000, 0x3ed7e000,
    0x3ed9e000, 0x3edbe000, 0x3edde000, 0x3edfe000, 0x3ee20000, 0x3ee40000, 0x3ee60000, 0x3ee80000, 0x3eea0000, 0x3eec0000, 0x3eee0000, 0x3ef00000,
    0x3ef20000, 0x3ef40000, 0x3ef60000, 0x3ef80000, 0x3efa0000, 0x3efc0000, 0x3efe0000, 0x3f001000, 0x3f011000, 0x3f021000, 0x3f031000, 0x3f041000,
    0x3f051000, 0x3f061000, 0x3f071000, 0x3f081000, 0x3f091000, 0x3f0a1000, 0x3f0b1000, 0x3f0c1000, 0x3f0d1000, 0x3f0e1000, 0x3f0f1000, 0x3f101000,
    0x3f111000, 0x3f121000, 0x3f131000, 0x3f141000, 0x3f151000, 0x3f161000, 0x3f171000, 0x3f181000, 0x3f191000, 0x3f1a1000, 0x3f1b1000, 0x3f1c1000,
    0x3f1d1000, 0x3f1e1000, 0x3f1f1000, 0x3f203000, 0x3f213000, 0x3f223000, 0x3f233000, 0x3f243000, 0x3f253000, 0x3f263000, 0x3f273000, 0x3f283000,
    0x3f293000, 0x3f2a3000, 0x3f2b3000, 0x3f2c3000, 0x3f2d3000, 0x3f2e3000, 0x3f2f3000, 0x3f303000, 0x3f313000, 0x3f323000, 0x3f333000, 0x3f343000,
    0x3f353000, 0x3f363000, 0x3f373000, 0x3f383000, 0x3f393000, 0x3f3a3000, 0x3f3b3000, 0x3f3c3000, 0x3f3d3000, 0x3f3e3000, 0x3f3f3000, 0x3f405000,
    0x3f415000, 0x3f425000, 0x3f435000, 0x3f445000, 0x3f455000, 0x3f465000, 0x3f475000, 0x3f485000, 0x3f495000, 0x3f4a5000, 0x3f4b5000, 0x3f4c5000,
    0x3f4d5000, 0x3f4e5000, 0x3f4f5000, 0x3f505000, 0x3f515000, 0x3f525000, 0x3f535000, 0x3f545000, 0x3f555000, 0x3f565000, 0x3f575000, 0x3f585000,
    0x3f595000, 0x3f5a5000, 0x3f5b5000, 0x3f5c5000, 0x3f5d5000, 0x3f5e5000, 0x3f5f5000, 0x3f607000, 0x3f617000, 0x3f627000, 0x3f637000, 0x3f647000,
    0x3f657000, 0x3f667000, 0x3f677000, 0x3f687000, 0x3f697000, 0x3f6a7000, 0x3f6b7000, 0x3f6c7000, 0x3f6d7000, 0x3f6e7000, 0x3f6f7000, 0x3f707000,
    0x3f717000, 0x3f727000, 0x3f737000, 0x3f747000, 0x3f757000, 0x3f767000, 0x3f777000, 0x3f787000, 0x3f797000, 0x3f7a7000, 0x3f7b7000, 0x3f7c7000,
    0x3f7d7000, 0x3f7e7000, 0x3f7f7000
};
static const uint FusedColorDecode[256] = {
    0x00000000, 0x39a00000, 0x3a200000, 0x3a700000, 0x3aa00000, 0x3ac80000, 0x3af00000, 0x3b0c0000, 0x3b200000, 0x3b340000, 0x3b480000, 0x3b5c0000,
    0x3b700000, 0x3b840000, 0x3b900000, 0x3b9c0000, 0x3baa0000, 0x3bb80000, 0x3bc60000, 0x3bd60000, 0x3be60000, 0x3bf60000, 0x3c030000, 0x3c0c0000,
    0x3c160000, 0x3c1f0000, 0x3c290000, 0x3c340000, 0x3c3e0000, 0x3c490000, 0x3c550000, 0x3c600000, 0x3c6c0000, 0x3c7a0000, 0x3c830000, 0x3c8a0000,
    0x3c910000, 0x3c980000, 0x3c9f0000, 0x3ca60000, 0x3cae0000, 0x3cb60000, 0x3cbe0000, 0x3cc60000, 0x3cce0000, 0x3cd70000, 0x3ce00000, 0x3ce90000,
    0x3cf20000, 0x3cfc0000, 0x3d030000, 0x3d080000, 0x3d0d0000, 0x3d120000, 0x3d170000, 0x3d1c0000, 0x3d220000, 0x3d280000, 0x3d2d0000, 0x3d330000,
    0x3d390000, 0x3d3f0000, 0x3d450000, 0x3d4c0000, 0x3d520000, 0x3d580000, 0x3d600000, 0x3d660000, 0x3d6c0000, 0x3d740000, 0x3d7a0000, 0x3d810000,
    0x3d850000, 0x3d880000, 0x3d8c0000, 0x3d900000, 0x3d940000, 0x3d980000, 0x3d9c0000, 0x3da00000, 0x3da40000, 0x3da90000, 0x3dad0000, 0x3db10000,
    0x3db60000, 0x3dba0000, 0x3dbf0000, 0x3dc30000, 0x3dc80000, 0x3dcd0000, 0x3dd10000, 0x3dd60000, 0x3ddb0000, 0x3de00000, 0x3de50000, 0x3dea0000,
    0x3df00000, 0x3df40000, 0x3dfa0000, 0x3e000000, 0x3e020000, 0x3e050000, 0x3e080000, 0x3e0b0000, 0x3e0e0000, 0x3e110000, 0x3e140000, 0x3e170000,
    0x3e1a0000, 0x3e1d0000, 0x3e200000, 0x3e230000, 0x3e260000, 0x3e290000, 0x3e2c0000, 0x3e300000, 0x3e330000, 0x3e360000, 0x3e3a0000, 0x3e3d0000,
    0x3e400000, 0x3e440000, 0x3e470000, 0x3e4b0000, 0x3e4e0000, 0x3e520000, 0x3e560000, 0x3e590000, 0x3e5d0000, 0x3e610000, 0x3e650000, 0x3e680000,
    0x3e6c0000, 0x3e700000, 0x3e740000, 0x3e780000, 0x3e7c0000, 0x3e800000, 0x3e820000, 0x3e840000, 0x3e860000, 0x3e880000, 0x3e8a0000, 0x3e8d0000,
    0x3e8f0000, 0x3e910000, 0x3e930000, 0x3e950000, 0x3e980000, 0x3e9a0000, 0x3e9c0000, 0x3e9e0000, 0x3ea10000, 0x3ea30000, 0x3ea50000, 0x3ea80000,
    0x3eaa0000, 0x3ead0000, 0x3eaf0000, 0x3eb20000, 0x3eb40000, 0x3eb60000, 0x3eb90000, 0x3ebc0000, 0x3ebe0000, 0x3ec10000, 0x3ec30000, 0x3ec60000,
    0x3ec80000, 0x3ecb0000, 0x3ece0000, 0x3ed10000, 0x3ed30000, 0x3ed60000, 0x3ed90000, 0x3edb0000, 0x3ede0000, 0x3ee10000, 0x3ee40000, 0x3ee70000,
    0x3eea0000, 0x3eed0000, 0x3ef00000, 0x3ef20000, 0x3ef60000, 0x3ef80000, 0x3efc0000, 0x3efe0000, 0x3f010000, 0x3f020000, 0x3f040000, 0x3f050000,
    0x3f070000, 0x3f090000, 0x3f0a0000, 0x3f0c0000, 0x3f0d0000, 0x3f0f0000, 0x3f110000, 0x3f120000, 0x3f140000, 0x3f160000, 0x3f170000, 0x3f190000,
    0x3f1b0000, 0x3f1c0000, 0x3f1e0000, 0x3f200000, 0x3f210000, 0x3f230000, 0x3f250000, 0x3f270000, 0x3f290000, 0x3f2a0000, 0x3f2c0000, 0x3f2e0000,
    0x3f300000, 0x3f320000, 0x3f330000, 0x3f350000, 0x3f370000, 0x3f390000, 0x3f3b0000, 0x3f3d0000, 0x3f3f0000, 0x3f410000, 0x3f430000, 0x3f450000,
    0x3f470000, 0x3f490000, 0x3f4b0000, 0x3f4d0000, 0x3f4f0000, 0x3f510000, 0x3f530000, 0x3f550000, 0x3f570000, 0x3f590000, 0x3f5b0000, 0x3f5d0000,
    0x3f5f0000, 0x3f610000, 0x3f630000, 0x3f650000, 0x3f680000, 0x3f6a0000, 0x3f6c0000, 0x3f6e0000, 0x3f700000, 0x3f720000, 0x3f740000, 0x3f760000,
    0x3f7a0000, 0x3f7c0000, 0x3f7e0000, 0x3f800000
};
static const uint FusedAlphaDecode[256] = {
    0x00000000, 0x3b808081, 0x3c008081, 0x3c40c0c1, 0x3c808081, 0x3ca0a0a1, 0x3cc0c0c1, 0x3ce0e0e1, 0x3d008081, 0x3d109091, 0x3d20a0a1, 0x3d30b0b1,
    0x3d40c0c1, 0x3d50d0d1, 0x3d60e0e1, 0x3d70f0f1, 0x3d808081, 0x3d888889, 0x3d909091, 0x3d989899, 0x3da0a0a1, 0x3da8a8a9, 0x3db0b0b1, 0x3db8b8b9,
    0x3dc0c0c1, 0x3dc8c8c9, 0x3dd0d0d1, 0x3dd8d8d9, 0x3de0e0e1, 0x3de8e8e9, 0x3df0f0f1, 0x3df8f8f9, 0x3e008081, 0x3e048485, 0x3e088889, 0x3e0c8c8d,
    0x3e109091, 0x3e149495, 0x3e189899, 0x3e1c9c9d, 0x3e20a0a1, 0x3e24a4a5, 0x3e28a8a9, 0x3e2cacad, 0x3e30b0b1, 0x3e34b4b5, 0x3e38b8b9, 0x3e3cbcbd,
    0x3e40c0c1, 0x3e44c4c5, 0x3e48c8c9, 0x3e4ccccd, 0x3e50d0d1, 0x3e54d4d5, 0x3e58d8d9, 0x3e5cdcdd, 0x3e60e0e1, 0x3e64e4e5, 0x3e68e8e9, 0x3e6ceced,
    0x3e70f0f1, 0x3e74f4f5, 0x3e78f8f9, 0x3e7cfcfd, 0x3e808081, 0x3e828283, 0x3e848485, 0x3e868687, 0x3e888889, 0x3e8a8a8b, 0x3e8c8c8d, 0x3e8e8e8f,
    0x3e909091, 0x3e929293, 0x3e949495, 0x3e969697, 0x3e989899, 0x3e9a9a9b, 0x3e9c9c9d, 0x3e9e9e9f, 0x3ea0a0a1, 0x3ea2a2a3, 0x3ea4a4a5, 0x3ea6a6a7,
    0x3ea8a8a9, 0x3eaaaaab, 0x3eacacad, 0x3eaeaeaf, 0x3eb0b0b1, 0x3eb2b2b3, 0x3eb4b4b5, 0x3eb6b6b7, 0x3eb8b8b9, 0x3ebababb, 0x3ebcbcbd, 0x3ebebebf,
    0x3ec0c0c1, 0x3ec2c2c3, 0x3ec4c4c5, 0x3ec6c6c7, 0x3ec8c8c9, 0x3ecacacb, 0x3ecccccd, 0x3ecececf, 0x3ed0d0d1, 0x3ed2d2d3, 0x3ed4d4d5, 0x3ed6d6d7,
    0x3ed8d8d9, 0x3edadadb, 0x3edcdcdd, 0x3edededf, 0x3ee0e0e1, 0x3ee2e2e3, 0x3ee4e4e5, 0x3ee6e6e7, 0x3ee8e8e9, 0x3eeaeaeb, 0x3eececed, 0x3eeeeeef,
    0x3ef0f0f1, 0x3ef2f2f3, 0x3ef4f4f5, 0x3ef6f6f7, 0x3ef8f8f9, 0x3efafafb, 0x3efcfcfd, 0x3efefeff, 0x3f008081, 0x3f018182, 0x3f028283, 0x3f038384,
    0x3f048485, 0x3f058586, 0x3f068687, 0x3f078788, 0x3f088889, 0x3f09898a, 0x3f0a8a8b, 0x3f0b8b8c, 0x3f0c8c8d, 0x3f0d8d8e, 0x3f0e8e8f, 0x3f0f8f90,
    0x3f109091, 0x3f119192, 0x3f129293, 0x3f139394, 0x3f149495, 0x3f159596, 0x3f169697, 0x3f179798, 0x3f189899, 0x3f19999a, 0x3f1a9a9b, 0x3f1b9b9c,
    0x3f1c9c9d, 0x3f1d9d9e, 0x3f1e9e9f, 0x3f1f9fa0, 0x3f20a0a1, 0x3f21a1a2, 0x3f22a2a3, 0x3f23a3a4, 0x3f24a4a5, 0x3f25a5a6, 0x3f26a6a7, 0x3f27a7a8,
    0x3f28a8a9, 0x3f29a9aa, 0x3f2aaaab, 0x3f2babac, 0x3f2cacad, 0x3f2dadae, 0x3f2eaeaf, 0x3f2fafb0, 0x3f30b0b1, 0x3f31b1b2, 0x3f32b2b3, 0x3f33b3b4,
    0x3f34b4b5, 0x3f35b5b6, 0x3f36b6b7, 0x3f37b7b8, 0x3f38b8b9, 0x3f39b9ba, 0x3f3ababb, 0x3f3bbbbc, 0x3f3cbcbd, 0x3f3dbdbe, 0x3f3ebebf, 0x3f3fbfc0,
    0x3f40c0c1, 0x3f41c1c2, 0x3f42c2c3, 0x3f43c3c4, 0x3f44c4c5, 0x3f45c5c6, 0x3f46c6c7, 0x3f47c7c8, 0x3f48c8c9, 0x3f49c9ca, 0x3f4acacb, 0x3f4bcbcc,
    0x3f4ccccd, 0x3f4dcdce, 0x3f4ececf, 0x3f4fcfd0, 0x3f50d0d1, 0x3f51d1d2, 0x3f52d2d3, 0x3f53d3d4, 0x3f54d4d5, 0x3f55d5d6, 0x3f56d6d7, 0x3f57d7d8,
    0x3f58d8d9, 0x3f59d9da, 0x3f5adadb, 0x3f5bdbdc, 0x3f5cdcdd, 0x3f5dddde, 0x3f5ededf, 0x3f5fdfe0, 0x3f60e0e1, 0x3f61e1e2, 0x3f62e2e3, 0x3f63e3e4,
    0x3f64e4e5, 0x3f65e5e6, 0x3f66e6e7, 0x3f67e7e8, 0x3f68e8e9, 0x3f69e9ea, 0x3f6aeaeb, 0x3f6bebec, 0x3f6ceced, 0x3f6dedee, 0x3f6eeeef, 0x3f6feff0,
    0x3f70f0f1, 0x3f71f1f2, 0x3f72f2f3, 0x3f73f3f4, 0x3f74f4f5, 0x3f75f5f6, 0x3f76f6f7, 0x3f77f7f8, 0x3f78f8f9, 0x3f79f9fa, 0x3f7afafb, 0x3f7bfbfc,
    0x3f7cfcfd, 0x3f7dfdfe, 0x3f7efeff, 0x3f800000
};

// The code the render target stores for x, from a first guess corrected by one code.
uint FusedStoredCode(float x, float guess, uniform bool alpha) {
    int k = clamp(int(round(guess * 255.0)), 0, 255);
    const float above = k < 255 ? asfloat(alpha ? FusedAlphaThreshold[k] : FusedColorThreshold[k]) : 2.0;
    const float below = k > 0 ? asfloat(alpha ? FusedAlphaThreshold[k - 1] : FusedColorThreshold[k - 1]) : -1.0;
    if (x >= above) k++;
    else if (x < below) k--;
    return uint(k);
}
// The value the history texture returns after this colour was written to it.
float4 FusedHistoryRoundTrip(float4 c) {
    c = saturate(c);
    const float3 guess = FusedLinearToSRGB(c.rgb);
    float4 result;
    [unroll] for (int i = 0; i < 3; i++) result[i] = asfloat(FusedColorDecode[FusedStoredCode(c[i], guess[i], false)]);
    result.a = asfloat(FusedAlphaDecode[FusedStoredCode(c.a, c.a, true)]);
    return result;
}

// Velocity source (FUSED_VELOCITY): 0 the velocity texture (SMAA's code), 1 computed here from the depth as
// DX10_SMAAGenerateCameraVelocityPS does and rounded to float16 like the R16G16 texture (no velocity pass), 2 zero
// (a frame with the previous frame's camera: the velocity pass would write zeros), 3 as 1 but only at this pixel:
// the alpha of a blended pixel uses this pixel's velocity instead of the two blended neighbours' (one evaluation).
// 5 as 1, reproducing on the measured GPU (RTX 3060 Ti) bit for bit what the velocity pass writes and the linear
// sampler then reads (FusedPassTexcoord, FusedLinearFilter; measured with Tools/Validation/texcoord_interpolation_probe.cpp
// and velocity_filter_probe.cpp): the texcoord the pass interpolates, the float16 store and the R16G16_FLOAT filter.
// Other GPUs may round these differently; the arithmetic is still that of 1.
// 4 (diagnostic, validation only): the velocity pass runs and the frame is that of 0; the output shows how the depth
// velocity of 5 and its filtered reads differ from the velocity texture's (FusedVelocityDiagnostic).
#ifndef FUSED_VELOCITY
#define FUSED_VELOCITY 0
#endif

#if FUSED_VELOCITY == 1 || FUSED_VELOCITY == 3 || FUSED_VELOCITY == 4 || FUSED_VELOCITY == 5
// The camera velocity at this pixel before the float16 rounding, as DX10_SMAAGenerateCameraVelocityPS computes it
// from the texcoord it is given.
float2 FusedDepthVelocityUnrounded(int2 pixel, float2 texcoord) {
    float depth = depthTex.Load(int3(pixel, 0)).r;
    float4 currentClip = float4(texcoord.x * 2.0 - 1.0, 1.0 - texcoord.y * 2.0, depth, 1.0);
    float4 worldPosition = mul(g_SMAAReprojection.CurrentViewProjInv, currentClip);
    worldPosition /= worldPosition.w;
    float4 currentUnjitteredClip = mul(g_SMAAReprojection.CurrentUnjitteredViewProj, worldPosition);
    float4 previousClip = mul(g_SMAAReprojection.PreviousViewProj, worldPosition);
    float2 currentUnjitteredNDC = currentUnjitteredClip.xy / currentUnjitteredClip.w;
    float2 previousNDC = previousClip.xy / previousClip.w;
    float2 currentUnjitteredUV = float2(currentUnjitteredNDC.x * 0.5 + 0.5, 0.5 - currentUnjitteredNDC.y * 0.5);
    float2 previousUV = float2(previousNDC.x * 0.5 + 0.5, 0.5 - previousNDC.y * 0.5);
    return currentUnjitteredUV - previousUV;
}
#endif

#if FUSED_VELOCITY == 4 || FUSED_VELOCITY == 5
#ifndef FUSED_TEXCOORD_STEP
#error FUSED_TEXCOORD_STEP (set by SMAA.cpp) is needed by FUSED_VELOCITY 4 and 5
#endif
// float32 to float16 bits in software, subnormals kept: mode 0 toward zero, 1 to nearest even, 2 to nearest with ties
// away from zero.
uint FusedHalfBits(float x, uniform int mode) {
    const uint f = asuint(x), sign = (f >> 16) & 0x8000, e = (f >> 23) & 0xff;
    uint m = f & 0x7fffff;
    const int he = int(e) - 112;
    if (he >= 31) return sign | 0x7c00;
    uint shift = 13, base = sign | (uint(max(he, 0)) << 10);
    if (he <= 0) {
        if (he < -10) return sign;
        m |= 0x800000;
        shift = uint(14 - he);
    }
    const uint hm = m >> shift, rem = m & ((1u << shift) - 1u), halfway = 1u << (shift - 1u);
    uint h = base | hm;
    if (mode == 1 && (rem > halfway || (rem == halfway && (hm & 1u) != 0))) h++;
    if (mode == 2 && rem >= halfway) h++;
    return h;
}
uint2 FusedHalfBits2(float2 v, uniform int mode) { return uint2(FusedHalfBits(v.x, mode), FusedHalfBits(v.y, mode)); }
// 2^k for k in -126..127, exact.
float FusedPow2(int k) { return asfloat(uint(k + 127) << 23); }
// a * b rounded toward zero (a, b positive and normal, the product normal).
float FusedMulTowardZero(float a, float b) {
    const float p = a * b;   // to nearest
    const uint ua = asuint(a), ub = asuint(b), up = asuint(p);
    const uint ma = (ua & 0x7fffff) | 0x800000, mb = (ub & 0x7fffff) | 0x800000, mp = (up & 0x7fffff) | 0x800000;
    // p lies above a * b when mp * 2^s > ma * mb, s = exponent(p) - exponent(a) - exponent(b) + 150 (23 or 24). The
    // difference is below 2^23 in magnitude, so the low 32 bits of both sides decide it.
    const uint s = ((up >> 23) & 0xff) + 150 - ((ua >> 23) & 0xff) - ((ub >> 23) & 0xff);
    return asint((mp << s) - ma * mb) > 0 ? asfloat(up - 1) : p;
}
// The texcoord the velocity pass gets at this pixel from the framework's full-screen triangle on the measured GPU:
// (pixel + 0.5) * step rounded toward zero, step = (2 * height, 2 * width) * RN(1 / (2 width * 2 height)) rounded
// toward zero (FUSED_TEXCOORD_STEP from SMAA.cpp). SMAA's own triangle interpolates another v, so this pass's
// texcoord.y cannot stand in for it.
float2 FusedPassTexcoord(int2 pixel) {
    const float2 step = FUSED_TEXCOORD_STEP;
    return float2(FusedMulTowardZero(float(pixel.x) + 0.5, step.x), FusedMulTowardZero(float(pixel.y) + 0.5, step.y));
}
// The linear sampler's read of an R16G16_FLOAT texture on the measured GPU (velocity_filter_probe.cpp, exact on
// random texels and coordinates): the coordinate to 21 fractional bits, to texels minus half a texel, to 8 fractional
// bits rounded half up (FusedLinearFilterTexel: the top-left texel and the fractions t); the corner weights
// w11 = t.x * t.y / 256 rounded half up and its complements in its row and column (sum 256, FusedLinearFilterWeights);
// per channel the texels of nonzero weight aligned to the largest exponent with 4 more bits, truncated toward zero,
// summed exactly and rounded to float16 to nearest with ties away from zero (FusedLinearFilterChannel).
int2 FusedLinearFilterTexel(float2 coord, out int2 t) {
    const int2 size = int2(SMAA_RT_METRICS.zw), c = int2(floor(coord * 2097152.0)), high = c >> 13, low = c & 8191;
    const int2 p = high * size + ((low * size + 4096) >> 13) - 128;   // floor(c * size / 2^13 + 0.5) - 128
    t = p & 255;
    return p >> 8;
}
int4 FusedLinearFilterWeights(int2 t) {   // texels 00, 10, 01, 11
    const int w11 = (t.x * t.y + 128) >> 8;
    return int4(256 - t.x - t.y + w11, t.x - w11, t.y - w11, w11);
}
float FusedLinearFilterChannel(float4 v, int4 w) {
    const int4 e = max(int4((asuint(v) >> 23) & 0xff) - 127, -14);
    const int4 used = (w > 0 && v != 0.0) ? e : -1000;
    const int top = max(max(used.x, used.y), max(used.z, used.w));
    if (top < -14) return 0.0;
    const int4 q = int4(v * FusedPow2(14 - top));   // toward zero
    const int sum = q.x * w.x + q.y * w.y + q.z * w.z + q.w * w.w;
    return f16tof32(FusedHalfBits(float(sum) * FusedPow2(top - 22), 2));
}
float2 FusedLinearFilter(float2 v00, float2 v10, float2 v01, float2 v11, int4 w) {
    return float2(FusedLinearFilterChannel(float4(v00.x, v10.x, v01.x, v11.x), w),
                  FusedLinearFilterChannel(float4(v00.y, v10.y, v01.y, v11.y), w));
}
#endif

#if FUSED_VELOCITY == 1 || FUSED_VELOCITY == 3 || FUSED_VELOCITY == 4 || FUSED_VELOCITY == 5
// f32tof16 rounds toward zero on the measured GPU, as the float16 render target store does.
float2 FusedDepthVelocity(int2 pixel) {
    pixel = clamp(pixel, int2(0, 0), int2(SMAA_RT_METRICS.zw) - 1);
#if FUSED_VELOCITY >= 4
    return f16tof32(f32tof16(FusedDepthVelocityUnrounded(pixel, FusedPassTexcoord(pixel))));
#else
    return f16tof32(f32tof16(FusedDepthVelocityUnrounded(pixel, (float2(pixel) + 0.5) * SMAA_RT_METRICS.xy)));
#endif
}
// What the linear sampler returns from the velocity texture at coord (8-bit filter weights).
float2 FusedDepthVelocityBilinear(float2 coord) {
    float2 p = round((coord * SMAA_RT_METRICS.zw - 0.5) * 256.0) / 256.0, f = floor(p), t = p - f;
    int2 i = int2(f);
    float2 v = FusedDepthVelocity(i);
    [branch] if (t.x > 0.0) v = lerp(v, FusedDepthVelocity(i + int2(1, 0)), t.x);
    [branch] if (t.y > 0.0) {
        float2 w = FusedDepthVelocity(i + int2(0, 1));
        [branch] if (t.x > 0.0) w = lerp(w, FusedDepthVelocity(i + int2(1, 1)), t.x);
        v = lerp(v, w, t.y);
    }
    return v;
}
#if FUSED_VELOCITY >= 4
// FusedLinearFilter on depth velocities; texels of zero weight are not computed.
float2 FusedDepthVelocityFiltered(float2 coord) {
    int2 t;
    const int2 i = FusedLinearFilterTexel(coord, t);
    const int4 w = FusedLinearFilterWeights(t);
    float2 v00 = float2(0.0, 0.0), v10 = v00, v01 = v00, v11 = v00;
    [branch] if (w.x > 0) v00 = FusedDepthVelocity(i);
    [branch] if (w.y > 0) v10 = FusedDepthVelocity(i + int2(1, 0));
    [branch] if (w.z > 0) v01 = FusedDepthVelocity(i + int2(0, 1));
    [branch] if (w.w > 0) v11 = FusedDepthVelocity(i + int2(1, 1));
    return FusedLinearFilter(v00, v10, v01, v11, w);
}
#define FUSED_VELOCITY_AT(coord) FusedDepthVelocityFiltered(coord)
#else
#define FUSED_VELOCITY_AT(coord) FusedDepthVelocityBilinear(coord)
#endif
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) FusedDepthVelocity(pixel)
#elif FUSED_VELOCITY == 2
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) float2(0.0, 0.0)
#define FUSED_VELOCITY_AT(coord) float2(0.0, 0.0)
#else
#define FUSED_VELOCITY_AT_PIXEL(pixel, coord) SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, coord))
#define FUSED_VELOCITY_AT(coord) SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, coord))
#endif

// SMAANeighborhoodBlendingPS with SMAA_REPROJECTION, its velocity reads replaced by FUSED_VELOCITY_AT; also returns
// the velocity at this pixel for the resolve.
float4 FusedNeighborhood(int2 pixel, float2 texcoord, float4 offset, out float2 pixelVelocity) {
    pixelVelocity = FUSED_VELOCITY_AT_PIXEL(pixel, texcoord);
    float4 a;
    a.x = SMAASample(blendTex, offset.xy).a; // Right
    a.y = SMAASample(blendTex, offset.zw).g; // Top
    a.wz = SMAASample(blendTex, texcoord).xz; // Bottom / Left
    SMAA_BRANCH
    if (dot(a, float4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        float4 color = SMAASampleLevelZero(colorTex, texcoord);
        color.a = sqrt(5.0 * length(pixelVelocity));
        return color;
    } else {
        bool h = max(a.x, a.z) > max(a.y, a.w); // max(horizontal) > max(vertical)
        float4 blendingOffset = float4(0.0, a.y, 0.0, a.w);
        float2 blendingWeight = a.yw;
        SMAAMovc(bool4(h, h, h, h), blendingOffset, float4(a.x, 0.0, a.z, 0.0));
        SMAAMovc(bool2(h, h), blendingWeight, a.xz);
        blendingWeight /= dot(blendingWeight, float2(1.0, 1.0));
        float4 blendingCoord = mad(blendingOffset, float4(SMAA_RT_METRICS.xy, -SMAA_RT_METRICS.xy), texcoord.xyxy);
        float4 color = blendingWeight.x * SMAASampleLevelZero(colorTex, blendingCoord.xy);
        color += blendingWeight.y * SMAASampleLevelZero(colorTex, blendingCoord.zw);
#if FUSED_VELOCITY == 3
        float2 velocity = pixelVelocity;
#else
        float2 velocity = blendingWeight.x * FUSED_VELOCITY_AT(blendingCoord.xy);
        velocity += blendingWeight.y * FUSED_VELOCITY_AT(blendingCoord.zw);
#endif
        color.a = sqrt(5.0 * length(velocity));
        return color;
    }
}

#if FUSED_VELOCITY == 4
// float16 bits ordered as integers (so the distance counts representable values; +0 and -0 are both 0).
int2 FusedHalfOrder(uint2 h) {
    const int2 m = int2(h & 0x7fff);
    return (h & 0x8000) != 0 ? -m : m;
}
uint FusedHalfDistance(uint2 a, uint2 b) {
    const int2 d = abs(FusedHalfOrder(a) - FusedHalfOrder(b));
    return uint(max(d.x, d.y));
}
float2 FusedTexelVelocity(int2 i) {
    return velocityTex.Load(int3(clamp(i, int2(0, 0), int2(SMAA_RT_METRICS.zw) - 1), 0)).rg;
}
// The output of variant 4 (exact 8-bit codes of the RGBA8 sRGB output, FusedColorDecode).
// R, all pixels, against the texture's velocity at this pixel: bit 0 the depth velocity of 5 (FusedPassTexcoord,
//    f32tof16) differs; bit 1 the same rounded to nearest even in software; bit 2 from this pass's interpolated
//    texcoord (f32tof16); bits 4-7 the float16 distance of bit 0's case, capped at 15.
// G, blended pixels, against the sampler's reads at the two blended coordinates: bit 0 FusedLinearFilter of the
//    texture's texels differs; bit 1 the earlier model (8-bit position rounded to even, float32 lerp, float16 to
//    nearest even) differs.
// B: bit 0 blended; bit 1 not blended and the sampler's read at texcoord differs from the pixel's texel; bit 2 this
//    function's sampler reads do not reproduce variant 0's alpha code (should never be set); bit 3 the alpha code of
//    variant 5 (depth velocity of 5 at this pixel, or FusedDepthVelocityFiltered at the blended coordinates) differs
//    from variant 0's; bit 4 (blended) the alpha code from FusedLinearFilter of the texture's texels differs.
float2 FusedTextureVelocityFiltered(float2 coord) {
    int2 t;
    const int2 i = FusedLinearFilterTexel(coord, t);
    return FusedLinearFilter(FusedTexelVelocity(i), FusedTexelVelocity(i + int2(1, 0)), FusedTexelVelocity(i + int2(0, 1)),
                             FusedTexelVelocity(i + int2(1, 1)), FusedLinearFilterWeights(t));
}
float2 FusedTextureVelocityEarlierModel(float2 coord) {
    const float2 p = round((coord * SMAA_RT_METRICS.zw - 0.5) * 256.0) / 256.0, f = floor(p), t = p - f;
    const int2 i = int2(f);
    const float2 r = lerp(lerp(FusedTexelVelocity(i), FusedTexelVelocity(i + int2(1, 0)), t.x),
                          lerp(FusedTexelVelocity(i + int2(0, 1)), FusedTexelVelocity(i + int2(1, 1)), t.x), t.y);
    return f16tof32(FusedHalfBits2(r, 1));
}
uint FusedAlphaCode(float a) { return FusedStoredCode(saturate(a), saturate(a), true); }
float4 FusedVelocityDiagnostic(int2 pixel, float2 texcoord, float4 offset, float alpha0) {
    const float2 texel = velocityTex.Load(int3(pixel, 0)).rg;
    const uint2 texelBits = f32tof16(texel);
    const float2 velocity5Unrounded = FusedDepthVelocityUnrounded(pixel, FusedPassTexcoord(pixel));
    const float2 velocity5 = f16tof32(f32tof16(velocity5Unrounded));
    uint r = 0;
    const uint distance = FusedHalfDistance(texelBits, f32tof16(velocity5Unrounded));
    if (distance != 0) r |= 1u;
    if (FusedHalfDistance(texelBits, FusedHalfBits2(velocity5Unrounded, 1)) != 0) r |= 2u;
    if (FusedHalfDistance(texelBits, f32tof16(FusedDepthVelocityUnrounded(pixel, texcoord))) != 0) r |= 4u;
    r |= min(distance, 15u) << 4;

    float4 a;
    a.x = SMAASample(blendTex, offset.xy).a; // Right
    a.y = SMAASample(blendTex, offset.zw).g; // Top
    a.wz = SMAASample(blendTex, texcoord).xz; // Bottom / Left
    uint g = 0, b = 0;
    float2 velocitySampler, velocityDepth;
    const uint code0 = FusedAlphaCode(alpha0);
    SMAA_BRANCH
    if (dot(a, float4(1.0, 1.0, 1.0, 1.0)) < 1e-5) {
        velocitySampler = SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, texcoord));
        if (any(velocitySampler != texel)) b |= 2u;
        velocityDepth = velocity5;
    } else {
        b |= 1u;
        bool h = max(a.x, a.z) > max(a.y, a.w);
        float4 blendingOffset = float4(0.0, a.y, 0.0, a.w);
        float2 blendingWeight = a.yw;
        SMAAMovc(bool4(h, h, h, h), blendingOffset, float4(a.x, 0.0, a.z, 0.0));
        SMAAMovc(bool2(h, h), blendingWeight, a.xz);
        blendingWeight /= dot(blendingWeight, float2(1.0, 1.0));
        float4 blendingCoord = mad(blendingOffset, float4(SMAA_RT_METRICS.xy, -SMAA_RT_METRICS.xy), texcoord.xyxy);
        const float2 s0 = SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, blendingCoord.xy));
        const float2 s1 = SMAA_DECODE_VELOCITY(SMAASampleLevelZero(velocityTex, blendingCoord.zw));
        const float2 f0 = FusedTextureVelocityFiltered(blendingCoord.xy), f1 = FusedTextureVelocityFiltered(blendingCoord.zw);
        if (any(f0 != s0) || any(f1 != s1)) g |= 1u;
        if (any(FusedTextureVelocityEarlierModel(blendingCoord.xy) != s0) || any(FusedTextureVelocityEarlierModel(blendingCoord.zw) != s1)) g |= 2u;
        velocitySampler = blendingWeight.x * s0;
        velocitySampler += blendingWeight.y * s1;
        float2 velocityFiltered = blendingWeight.x * f0;
        velocityFiltered += blendingWeight.y * f1;
        if (FusedAlphaCode(sqrt(5.0 * length(velocityFiltered))) != code0) b |= 16u;
        velocityDepth = blendingWeight.x * FusedDepthVelocityFiltered(blendingCoord.xy);
        velocityDepth += blendingWeight.y * FusedDepthVelocityFiltered(blendingCoord.zw);
    }
    if (FusedAlphaCode(sqrt(5.0 * length(velocitySampler))) != code0) b |= 4u;
    if (FusedAlphaCode(sqrt(5.0 * length(velocityDepth))) != code0) b |= 8u;
    return float4(asfloat(FusedColorDecode[r]), asfloat(FusedColorDecode[g]), asfloat(FusedColorDecode[b]), 1.0);
}
#endif

void FusedT2xReprojectionNeighborhoodPS(float4 position : SV_POSITION, float2 texcoord : TEXCOORD0, float4 offset : TEXCOORD1,
                                        out float4 output : SV_TARGET0, out float4 spatial : SV_TARGET1) {
#if FUSED_VELOCITY == 0 || FUSED_VELOCITY == 4
    spatial = DX10_SMAANeighborhoodBlendingPS(position, texcoord, offset);
    float2 velocity = -SMAA_DECODE_VELOCITY(SMAASamplePoint(velocityTex, texcoord).rg);
#else
    float2 pixelVelocity;
    spatial = FusedNeighborhood(int2(position.xy), texcoord, offset, pixelVelocity);
    float2 velocity = -pixelVelocity;
#endif
    // Timing trial (FUSED_ROUNDTRIP): 0 this frame's colour as computed, 1 the exact sRGB curve, 2 the measured GPU tables.
#ifndef FUSED_ROUNDTRIP
#define FUSED_ROUNDTRIP 2
#endif
#if FUSED_ROUNDTRIP == 0
    float4 current = spatial;
#elif FUSED_ROUNDTRIP == 1
    float4 current = float4(FusedSRGBToLinear(round(FusedLinearToSRGB(spatial.rgb) * 255.0) / 255.0), round(saturate(spatial.a) * 255.0) / 255.0);
#else
    float4 current = FusedHistoryRoundTrip(spatial);
#endif
    float4 previous = SMAASamplePoint(colorTexPrev, texcoord + velocity);
    float delta = abs(current.a * current.a - previous.a * previous.a) / 5.0;
    float weight = 0.5 * saturate(1.0 - sqrt(delta) * SMAA_REPROJECTION_WEIGHT_SCALE);
    output = lerp(current, previous, weight);
#if FUSED_VELOCITY == 4
    output = FusedVelocityDiagnostic(int2(position.xy), texcoord, offset, spatial.a);
#endif
}
