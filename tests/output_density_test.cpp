// Offline check of the output density (quad/output_density.h): the composed output at the focus views' density, capped
// by the runtime's largest image and [quad] output_density_max, in steps that hold still, the chain rounded up.
#include <cmath>

#include "quad/fixed_output.h"
#include "quad/output_density.h"
#include "quad/qvfr_settings.h"
#include "test_util.h"

using namespace simqvfr;

namespace {

bool near_(double a, double b) { return std::abs(a - b) < 1e-9; }

}  // namespace

int SIM_QVFR_TEST_MAIN() {
    // A 35% box at 200% density: the focus views are 0.7 native widths over 0.35 of the FOV's tangents.
    const double eyeTan = 2.0, nativeW = 2000;
    check(std::abs(output_density_wanted(0.7 * nativeW, 0.35 * eyeTan, nativeW, eyeTan) - 2.0) < 1e-9,
          "wanted: 200% density gives two texels per native pixel");
    check(std::abs(output_density_wanted(0.35 * nativeW, 0.35 * eyeTan, nativeW, eyeTan) - 1.0) < 1e-9,
          "wanted: 100% density gives one");
    check(output_density_wanted(0, 1, nativeW, eyeTan) == 1 && output_density_wanted(100, 0, nativeW, eyeTan) == 1 &&
              output_density_wanted(100, 1, 0, eyeTan) == 1,
          "wanted: unknown inputs mean native");

    // output_density_cap(nativeW, nativeH, largest view W, H, largest swapchain image W, H, output_density_max, slices)
    check(near_(output_density_cap(2000, 2000, 0, 0, 0, 0, 400), 4.0),
          "cap: no runtime limit, output_density_max 400%");
    check(near_(output_density_cap(2000, 2000, 5000, 8000, 16384, 16384, 400), 2.5),
          "cap: the runtime's largest view, per eye (not halved)");
    check(near_(output_density_cap(2000, 2000, 10000, 8000, 10000, 16384, 400), 2.5),
          "cap: both eyes side by side within half the largest swapchain image");
    check(near_(output_density_cap(2000, 2000, 16000, 3000, 0, 0, 400), 1.5), "cap: the runtime's largest height");
    check(near_(output_density_cap(2000, 2000, 16000, 8000, 0, 0, 150), 1.5), "cap: output_density_max 150%");
    check(near_(output_density_cap(2000, 2000, 16000, 8000, 0, 0, 100), 1.0), "cap: 100% is native, as before");
    check(near_(output_density_cap(2000, 2000, 1500, 1500, 0, 0, 400), 1.0), "cap: never below native");
    // LMU on SteamVR: a 5190 x 4168 eye, the runtime's largest image 16384 x 16384. The chain is two eyes
    // across: 200% made it 20760 wide, past what a texture can be, and the right eye was broken.
    const double lmu = output_density_cap(5190, 4168, 16384, 16384, 16384, 16384, 400);
    check(2 * std::lround(5190 * lmu) <= 16384 && lmu > 1.5,
          "cap: two eyes at the cap fit the largest swapchain image");
    check(2 * std::lround(5190 * output_density_cap(5190, 4168, 0, 0, 0, 0, 400)) <= 16384,
          "cap: with no runtime limit, the texture limit");
    check(output_eye_max_width(16384, 16384) == 8192 && output_eye_max_width(0, 0) == 8192 &&
              output_eye_max_width(40000, 40000) == 8192 && output_eye_max_height(0, 0) == 16384,
          "the chain's eye side by side: half the largest swapchain image, at most the texture limit");

    // HP Reverb G2 on Windows Mixed Reality: 3300 x 3228 recommended, 6324 x 6188 largest view, 16384 largest
    // swapchain image. Halving the per-view maximum gave 3162 px eyes, below the recommended 3300, and WMR showed
    // every such projection view black. Each eye may now be up to 6324 (the whole view), the pair within 16384.
    check(output_eye_max_width(6324, 16384) == 6324 && output_eye_max_height(6188, 16384) == 6188,
          "G2: the per-view maximum is the eye's, not the chain's");
    check(!output_eyes_in_slices(3300, 16384), "G2: two native eyes fit side by side");
    const double g2 = output_density_cap(3300, 3228, 6324, 6188, 16384, 16384, 400);
    check(g2 >= 1.0 && std::lround(3300 * g2) >= 3300 && std::lround(3300 * g2) <= 6324,
          "G2: the eye at 100% is 3300, never below the recommended size");
    check(
        std::lround(3300 * output_density_cap(3300, 3228, 6324, 6188, 16384, 16384, 100)) == 3300 && 2 * 3300 <= 16384,
        "G2 at 100%: eye 3300, chain 6600 side by side");
    check(near_(g2, 6324.0 / 3300), "G2 at 400% wanted: capped by the largest view, per eye");

    // Varjo (LMU, a 4148 x 3556 eye, the runtime's largest view 4148 x 4148, its largest swapchain image 16384):
    // two native eyes (8296) fit side by side, each at its native width, the per-view maximum.
    check(!output_eyes_in_slices(4148, 16384) && output_eye_max_width(4148, 16384) == 4148,
          "Varjo: side by side at the native width now that the per-view maximum isn't halved");
    check(near_(output_density_cap(4148, 3556, 4148, 4148, 16384, 16384, 400), 1.0),
          "Varjo: no density above native (its largest view is the native eye)");
    // Slices where two eyes don't fit across the largest swapchain image: each eye then gets its whole view.
    check(output_eyes_in_slices(4148, 8000) && output_eye_max_width(4148, 8000, true) == 4148 &&
              output_eye_max_width(4148, 8000) == 4000,
          "slices: two eyes over the swapchain limit go a slice each, not halved");
    check(output_eyes_in_slices(9000, 16384) && output_eye_max_width(12000, 16384, true) == 12000 &&
              near_(output_density_cap(9000, 4000, 12000, 8000, 16384, 16384, 400, true), 12000.0 / 9000),
          "slices: an eye over half the texture limit, at its largest view");
    check(near_(output_density_cap(2000, 2000, 10000, 8000, 10000, 10000, 400, true), 4.0),
          "cap: in slices, the runtime's largest view per eye");
    check(!output_eyes_in_slices(5190, 16384) && !output_eyes_in_slices(3172, 0) && !output_eyes_in_slices(2000, 0) &&
              !output_eyes_in_slices(0, 4148),
          "slices: not where two native eyes fit (SteamVR, WMR, no limit), nor with the eye unknown");
    check(output_eyes_in_slices(8200, 0), "slices: an eye over half the texture limit");
    check(kOutputDensityMax.def == 400 && kOutputDensityMax.min == 100 && kOutputDensityMax.clamp(50) == 100,
          "the ini key: default 400, at least 100");

    check(near_(output_density_next(2.0, 1.0, 4.0), 2.0), "next: moves to the wanted scale");
    check(near_(output_density_next(0.6, 1.0, 4.0), 1.0), "next: density below 100% stays native");
    check(near_(output_density_next(3.0, 1.0, 1.7), 1.7), "next: capped");
    check(near_(output_density_next(1.72, 1.70, 4.0), 1.70) && near_(output_density_next(1.68, 1.70, 4.0), 1.70),
          "next: holds within the hold band (no flicker)");
    check(near_(output_density_next(1.80, 1.70, 4.0), 1.80), "next: a step past the band moves");
    check(near_(output_density_next(2.0, 2.0, 1.5), 1.5), "next: a lowered cap pulls the current scale down");
    check(near_(output_density_next(1.0, 1.02, 4.0), 1.02) && near_(output_density_next(0.9, 1.02, 4.0), 1.0),
          "next: back to native once clearly below");

    check(near_(output_chain_scale(1.0, 4.0), 1.0) && near_(output_chain_scale(1.05, 4.0), 1.25) &&
              near_(output_chain_scale(2.0, 4.0), 2.0) && near_(output_chain_scale(2.0, 1.8), 1.8),
          "chain: rounded up to quarter steps, within the cap");

    check(output_density_pixels(2000, 1.0, 1.0, 0) == 2000 && output_density_pixels(2000, 1.7, 1.0, 4000) == 3400,
          "pixels: native times the scale");
    check(output_density_pixels(2000, 1.7, 0.8, 4000) == 2720, "pixels: the FOV crop's kept share");
    check(output_density_pixels(2000, 2.5, 1.0, 4000) == 4000, "pixels: never past the chain's eye");
    check(output_density_pixels(2000, 0, 1.0, 0) == 1, "pixels: at least one");

    // The video memory left (a 5190x4168 eye at 158%, 1.2 GB, beside ACC at 11.5 of 12.75 GB)
    const double mb = 1024.0 * 1024.0, gb = 1024.0 * mb;
    const double tight = output_vram_scale(1.58, 5190, 4168, 3, 12752 * mb - 11472 * mb, gb);
    check(near_(tight, 1.0), "video memory: 1.3 GB left, 1 GB kept: the native chain");
    const double roomy = output_vram_scale(1.58, 5190, 4168, 3, 15227 * mb - 6535 * mb, gb);
    check(near_(roomy, 1.58), "video memory: 8.5 GB left: the chain as wanted");
    const double between = output_vram_scale(1.58, 5190, 4168, 3, 3.0 * gb, gb);
    const double used = 2.0 * 4.0 * 2.0 * 5190 * 4168 * 3 * between * between;
    check(between > 1.0 && between < 1.58 && used <= 2.0 * gb && std::fabs(between / 0.05 - std::round(between / 0.05)) < 1e-9,
          "video memory: 3 GB left: the largest step whose chain (both copies) fits 2 GB");
    check(near_(output_vram_scale(1.0, 5190, 4168, 3, 0, gb), 1.0), "video memory: native stays native");

    // wmr fixed output (quad/fixed_output.h): on Windows Mixed Reality only unless the key says.
    check(runtime_is_wmr("Windows Mixed Reality Runtime") && !runtime_is_wmr("SteamVR/OpenXR") &&
              !runtime_is_wmr("Pimax OpenXR") && !runtime_is_wmr(""),
          "fixed: Windows Mixed Reality told by its runtime name");
    check(fixed_output_on(kFixedOutputAuto, true) && !fixed_output_on(kFixedOutputAuto, false),
          "fixed: auto is on for WMR only");
    check(!fixed_output_on(0, true) && fixed_output_on(1, false) && fixed_output_on(1, true),
          "fixed: 0 turns it off on WMR, 1 forces it anywhere");
    // An HP Reverb G2: 3300x3228 recommended, 6324x6188 largest view, 16384 largest swapchain image.
    const FixedOutputChain reverb = fixed_output_chain(3300, 3228, 16384, 16384, false);
    check(reverb.eyeW == 3300 && reverb.eyeH == 3228 && !reverb.slices && reverb.fits,
          "fixed: the G2's chain eye is exactly the recommended 3300x3228, side by side");
    const FixedOutputChain wide = fixed_output_chain(9000, 8000, 16384, 16384, false);
    check(wide.eyeW == 9000 && !wide.slices && !wide.fits, "fixed: two eyes past the swapchain limit: said not to fit");
    const FixedOutputChain sliced = fixed_output_chain(9000, 8000, 16384, 16384, true);
    check(sliced.slices && sliced.fits, "fixed: the D3D11 chain in slices where two eyes don't fit");
    const XrRect2Di r1 = fixed_output_rect(1, 3300, false, 3300, 3228);
    check(r1.offset.x == 3300 && r1.offset.y == 0 && r1.extent.width == 3300 && r1.extent.height == 3228,
          "fixed: eye 1's rect the whole recommended eye from its half");
    check(fixed_output_rect(1, 9000, true, 9000, 8000).offset.x == 0, "fixed: in slices each eye from the left");
    // ACE's first frame: its 2640x1291 eye image, rects 0,0 and 1320,0 of 1320x1291, enlarged over 3300x3228 each.
    const XrRect2Di ace[2] = {{{0, 0}, {1320, 1291}}, {{1320, 0}, {1320, 1291}}};
    const FixedUpscale up = fixed_output_upscale(2640, 1291, ace, 3300, 3300, 3228);
    check(near_(up.src[1][0], 0.5) && near_(up.src[1][2], 0.5) && near_(up.src[0][3], 1.0) && up.dst[1][0] == 3300 &&
              up.dst[1][2] == 3300 && up.dst[1][3] == 3228,
          "fixed: ACE's halves enlarged over the whole eye of our chain");
    const XrRect2Di none[2] = {};
    const FixedUpscale halves = fixed_output_upscale(2640, 1291, none, 3300, 3300, 3228);
    check(
        halves.from[1].offset.x == 1320 && halves.from[1].extent.width == 1320 && halves.from[0].extent.height == 1291,
        "fixed: no rects known yet: its image's halves");
    const XrRect2Di outside[2] = {{{0, 0}, {1320, 1291}}, {{2000, 0}, {1320, 1291}}};
    check(fixed_output_upscale(2640, 1291, outside, 3300, 3300, 3228).from[1].offset.x == 1320,
          "fixed: a rect past the image: its half instead");
    const XrRect2Di live[2] = {{{0, 0}, {1000, 980}}, {{1000, 0}, {1000, 980}}};
    const FixedUpscale shrunk = fixed_output_upscale(2640, 1291, live, 3300, 3300, 3228);
    check(std::abs(shrunk.src[1][0] - 1000.0 / 2640) < 1e-6 && std::abs(shrunk.src[1][3] - 980.0 / 1291) < 1e-6 &&
              shrunk.dst[0][2] == 3300,
          "fixed: a live periphery region enlarged over the whole eye too");
    check(fixed_output_upscale(0, 1291, ace, 3300, 3300, 3228).dst[0][2] == 0, "fixed: no game image: nothing drawn");
    return test_result();
}
