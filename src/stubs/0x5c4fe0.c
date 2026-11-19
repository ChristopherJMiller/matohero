/* Builds a gamma table: scale = brightness * 255 / 255^gamma, then table[i] = min(255,
 * i^gamma * scale) through NuPowFast (optimized code past the engine; name ours). */
// STUB: BIONICLE 0x5c4fe0
void NuBuildGammaTable(float gamma, float brightness, unsigned char *table) {
}
