// Liste 1 item 4: how much of the temporal history is kept where the picture grew since the previous frame (walking towards something, the aim's zoom; growth 0.05: by 5 %, running up
// a ramp). The history is the smaller, softer picture drawn larger, and it grows softer with every frame it is kept: a short one is sharper, has less error and flickers less. With 0.12
// in both, thin lines ahead had half of SSAA's depth while walking forward with TAAU (ramp, frames 8-60: sharpness 0.70 -> 0.77 of SSAA's, the silhouettes' error 9.2 -> 8.2 levels) and
// three quarters with native TAA (0.82 -> 0.86, 6.1 -> 5.8). TAAU's own samples lie between the output's pixels, native TAA has one per pixel and flickers when it keeps less
const float kGrowthTAAU = 0.025;
const float kGrowthTAA = 0.07;
// Items 2, 4, 7, 11: while the camera moves ExactHist.cqsh makes the pixels of TAAU of the raw samples of the last frames; the accumulated weight in the history's alpha marks them. They
// have not been resampled and need next to nothing of what makes up for that softness (0.4 drew the lines 8 - 13 % darker than SSAA's, 0 left the textures at 0.86 of its contrast)
const float kRawWeight = 4.5;
const float kRawKept = 0.15;
const float kRawCovered = 1e-4;   // RawFrame.cqsh writes it for the distance of a sample that something transparent covers: no surface's
float HistoryKept(float growth, float share)
{
    return share / (share + max(growth, 0.0));
}
