// Lost Labyrinth: Portals - Axmol port
// Body outline as DrawNode, see BodyShape.h. The point data was traced from graphics/Body.png
// (skeleton of the grey strokes, smoothed and simplified), stroke width and grey come from the image too.
#include "BodyShape.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <span>
#include <vector>

using namespace ax;

namespace
{
struct Stroke
{
    uint16_t first;   // index into kPoints
    uint16_t count;   // number of points of this open polyline
    float thickness;  // DrawNode::drawSegment thickness in image units
    uint8_t grey;     // stroke colour (grey value 0..255)
};

// clang-format off
constexpr Vec2 kPoints[] = {
    {125.f, 248.f}, {127.f, 243.9f}, {127.8f, 241.f}, {128.2f, 228.f}, {130.f, 215.f}, {339.f, 372.f},
    {340.f, 371.f}, {341.f, 368.8f}, {342.f, 362.f}, {341.7f, 348.f}, {341.f, 345.2f}, {339.4f, 343.2f},
    {337.1f, 343.2f}, {335.f, 345.2f}, {334.2f, 348.f}, {333.5f, 354.9f}, {331.f, 359.f}, {354.f, 361.f},
    {356.2f, 358.6f}, {359.4f, 351.1f}, {360.5f, 349.4f}, {362.7f, 348.2f}, {364.f, 348.8f}, {364.8f, 351.1f},
    {364.7f, 356.f}, {361.9f, 365.f}, {360.1f, 375.f}, {357.6f, 383.f}, {357.6f, 386.6f}, {358.6f, 387.7f},
    {361.1f, 387.6f}, {368.f, 383.6f}, {372.f, 382.3f}, {375.6f, 382.6f}, {376.5f, 383.6f}, {376.5f, 385.2f},
    {373.9f, 389.f}, {358.f, 405.9f}, {345.1f, 416.1f}, {342.7f, 419.f}, {341.3f, 422.f}, {337.2f, 445.f},
    {333.6f, 462.f}, {329.8f, 477.f}, {326.f, 490.f}, {320.2f, 505.f}, {314.5f, 515.f}, {310.5f, 521.f},
    {309.f, 525.f}, {308.2f, 530.f}, {307.9f, 539.f}, {305.6f, 559.f}, {302.5f, 575.f}, {296.9f, 594.f},
    {296.8f, 623.f}, {295.1f, 632.f}, {292.3f, 642.f}, {289.7f, 648.f}, {285.7f, 654.f}, {279.f, 660.7f},
    {273.f, 665.1f}, {266.f, 668.6f}, {258.f, 671.5f}, {249.f, 672.8f}, {242.f, 673.f}, {357.f, 356.f},
    {354.f, 356.f}, {262.f, 614.f}, {259.2f, 609.f}, {257.2f, 599.f}, {256.3f, 588.f}, {257.8f, 580.f},
    {257.9f, 575.f}, {255.3f, 562.f}, {251.2f, 526.f}, {251.f, 507.f}, {254.3f, 477.f}, {256.4f, 463.f},
    {264.8f, 423.f}, {264.f, 411.f}, {265.7f, 400.f}, {267.f, 387.f}, {267.f, 328.f}, {265.7f, 315.f},
    {255.1f, 240.f}, {255.2f, 230.f}, {258.9f, 197.f}, {258.8f, 168.f}, {256.7f, 150.f}, {250.6f, 122.f},
    {246.3f, 95.f}, {244.1f, 74.f}, {244.f, 61.f}, {245.f, 48.f}, {246.4f, 44.f}, {248.3f, 41.f},
    {254.f, 35.1f}, {258.f, 32.f}, {269.f, 26.7f}, {278.f, 21.5f}, {283.9f, 18.9f}, {285.7f, 17.6f},
    {287.1f, 15.1f}, {286.8f, 13.6f}, {285.f, 12.4f}, {282.f, 12.f}, {150.f, 752.f}, {153.6f, 740.f},
    {155.5f, 729.f}, {158.3f, 722.f}, {161.4f, 717.f}, {164.3f, 713.4f}, {169.f, 709.3f}, {175.f, 705.f},
    {160.f, 124.f}, {164.f, 131.f}, {180.f, 680.f}, {179.4f, 683.2f}, {177.6f, 688.f}, {172.f, 699.f},
    {117.f, 5.f}, {117.4f, 7.2f}, {118.7f, 9.3f}, {119.9f, 10.f}, {122.f, 10.f}, {100.f, 9.f},
    {102.3f, 7.6f}, {105.f, 6.7f}, {124.f, 3.6f}, {129.f, 3.9f}, {135.f, 6.f}, {149.f, 14.5f},
    {159.9f, 17.3f}, {162.3f, 19.3f}, {164.1f, 23.f}, {164.2f, 27.f}, {161.7f, 37.f}, {162.f, 49.f},
    {161.1f, 58.f}, {163.3f, 79.f}, {165.7f, 95.f}, {167.f, 107.f}, {165.8f, 123.f}, {164.3f, 131.f},
    {164.2f, 135.f}, {167.6f, 150.f}, {169.6f, 162.f}, {172.8f, 189.f}, {172.f, 203.f}, {175.f, 227.f},
    {175.f, 239.f}, {174.3f, 246.f}, {175.f, 253.f}, {175.1f, 274.f}, {177.3f, 298.f}, {183.8f, 337.f},
    {185.9f, 361.f}, {186.1f, 374.f}, {187.f, 380.f}, {247.f, 215.f}, {248.8f, 227.f}, {249.1f, 240.f},
    {249.6f, 243.f}, {252.4f, 247.7f}, {254.5f, 249.4f}, {256.f, 250.f}, {213.f, 132.f}, {211.1f, 127.f},
    {210.2f, 121.f}, {210.2f, 102.f}, {215.f, 65.f}, {215.3f, 52.f}, {214.3f, 45.f}, {214.9f, 37.f},
    {212.2f, 27.f}, {212.7f, 22.f}, {214.4f, 19.4f}, {217.f, 17.5f}, {229.f, 14.1f}, {234.f, 11.5f},
    {243.f, 5.9f}, {248.f, 4.f}, {253.f, 3.6f}, {263.f, 5.3f}, {269.f, 7.f}, {212.f, 131.f},
    {214.f, 131.f}, {45.f, 372.f}, {44.7f, 356.f}, {42.f, 345.2f}, {41.1f, 343.6f}, {39.7f, 342.8f},
    {37.3f, 343.1f}, {36.f, 344.3f}, {35.3f, 346.1f}, {34.9f, 357.9f}, {34.f, 362.f}, {44.f, 354.f},
    {48.f, 351.9f}, {49.9f, 351.6f}, {51.4f, 352.1f}, {52.4f, 353.3f}, {52.9f, 356.f}, {53.2f, 366.f},
    {55.3f, 382.f}, {56.5f, 389.f}, {59.5f, 399.f}, {60.f, 411.f}, {61.4f, 417.f}, {69.9f, 438.f},
    {93.5f, 489.f}, {97.8f, 503.f}, {103.f, 526.f}, {116.f, 566.f}, {117.2f, 568.7f}, {119.f, 571.f},
    {101.f, 8.f}, {101.7f, 11.9f}, {102.8f, 14.f}, {104.f, 15.f}, {101.f, 9.f}, {97.1f, 9.5f},
    {91.3f, 12.5f}, {89.9f, 14.3f}, {90.2f, 16.f}, {91.3f, 17.6f}, {93.1f, 18.8f}, {99.f, 21.3f},
    {108.f, 26.5f}, {119.f, 32.f}, {123.f, 35.1f}, {129.3f, 41.3f}, {130.8f, 44.f}, {131.8f, 48.f},
    {132.1f, 62.f}, {133.f, 70.f}, {131.6f, 88.f}, {127.7f, 112.f}, {119.4f, 155.f}, {118.1f, 168.f},
    {118.1f, 199.f}, {120.8f, 222.f}, {122.f, 238.f}, {120.7f, 250.f}, {116.3f, 277.f}, {111.3f, 316.f},
    {110.1f, 329.f}, {110.f, 343.f}, {109.1f, 352.f}, {110.f, 362.f}, {110.f, 389.f}, {112.2f, 406.9f},
    {113.f, 411.f}, {217.f, 124.f}, {213.f, 132.f}, {189.f, 379.f}, {189.7f, 376.7f}, {190.8f, 367.f},
    {193.3f, 337.f}, {195.4f, 322.f}, {199.7f, 298.f}, {201.8f, 275.f}, {202.f, 255.f}, {202.9f, 246.f},
    {202.f, 237.f}, {202.f, 227.f}, {203.9f, 212.f}, {204.f, 195.f}, {205.2f, 180.f}, {209.3f, 151.f},
    {211.5f, 141.f}, {213.f, 131.f}, {226.f, 214.f}, {222.2f, 219.f}, {219.1f, 226.f}, {217.3f, 233.f},
    {217.5f, 242.f}, {214.f, 249.f}, {38.f, 372.f}, {36.9f, 371.f}, {35.8f, 368.8f}, {26.4f, 344.2f},
    {24.6f, 342.2f}, {23.f, 341.9f}, {21.1f, 343.3f}, {20.5f, 346.f}, {22.5f, 355.f}, {23.5f, 363.f},
    {25.5f, 370.9f}, {26.f, 375.f}, {256.f, 672.f}, {249.f, 677.f}, {223.f, 688.4f}, {218.3f, 691.6f},
    {216.2f, 695.f}, {215.f, 702.f}, {215.3f, 715.f}, {220.8f, 727.f}, {223.5f, 740.f}, {225.6f, 747.f},
    {226.f, 752.f}, {276.f, 9.f}, {280.6f, 9.9f}, {283.f, 12.f}, {277.f, 9.f}, {273.9f, 7.4f},
    {268.f, 7.f}, {121.f, 587.f}, {119.3f, 581.f}, {118.8f, 573.f}, {120.7f, 564.f}, {123.8f, 541.f},
    {125.9f, 521.f}, {126.f, 512.f}, {125.1f, 504.f}, {124.8f, 493.f}, {120.6f, 462.f}, {116.5f, 443.f},
    {113.5f, 433.f}, {112.3f, 426.f}, {112.1f, 420.f}, {113.f, 410.f}, {120.f, 585.f}, {120.7f, 587.3f},
    {120.8f, 591.f}, {118.6f, 605.f}, {117.4f, 609.9f}, {115.f, 614.f}, {219.f, 203.f}, {223.6f, 191.f},
    {226.9f, 179.f}, {228.f, 171.f}, {228.f, 152.f}, {135.f, 673.f}, {128.f, 672.8f}, {120.f, 671.6f},
    {112.f, 668.9f}, {107.f, 666.5f}, {100.f, 661.8f}, {94.1f, 656.9f}, {88.3f, 650.f}, {85.f, 644.f},
    {82.4f, 636.f}, {80.2f, 625.f}, {79.f, 610.f}, {80.f, 599.f}, {79.7f, 594.f}, {73.9f, 575.f},
    {71.3f, 561.f}, {68.2f, 535.f}, {67.f, 512.f}, {167.f, 668.f}, {177.f, 666.7f}, {180.9f, 665.6f},
    {183.3f, 663.8f}, {186.f, 660.f}, {352.f, 369.f}, {353.5f, 363.f}, {354.5f, 355.f}, {356.5f, 347.f},
    {356.3f, 344.2f}, {354.7f, 342.3f}, {352.3f, 342.8f}, {350.3f, 345.1f}, {346.9f, 353.f}, {344.6f, 359.9f},
    {342.f, 364.f}, {132.f, 20.f}, {141.f, 26.f}, {256.f, 587.f}, {249.8f, 581.7f}, {244.f, 578.3f},
    {239.f, 576.5f}, {231.f, 575.f}, {257.f, 12.f}, {258.6f, 8.9f}, {259.f, 5.f}, {44.f, 353.f},
    {44.f, 354.f}, {45.f, 355.f}, {163.f, 714.f}, {162.2f, 709.9f}, {161.9f, 702.f}, {160.4f, 693.3f},
    {159.4f, 691.8f}, {152.f, 687.3f}, {129.f, 677.3f}, {123.4f, 674.3f}, {121.f, 672.f}, {232.f, 467.f},
    {231.f, 461.f}, {227.2f, 451.f}, {222.8f, 445.1f}, {216.f, 439.f}, {121.f, 587.f}, {128.f, 581.3f},
    {133.f, 578.5f}, {142.f, 575.7f}, {149.f, 575.f}, {332.f, 372.f}, {331.8f, 364.f}, {330.1f, 355.1f},
    {329.5f, 353.3f}, {328.4f, 352.1f}, {326.2f, 351.8f}, {324.2f, 353.3f}, {323.2f, 356.f}, {322.9f, 368.f},
    {320.9f, 387.f}, {316.8f, 400.f}, {316.5f, 403.f}, {316.8f, 410.f}, {314.8f, 418.f}, {307.1f, 437.f},
    {290.3f, 473.f}, {282.4f, 491.f}, {278.8f, 503.f}, {277.3f, 513.f}, {272.6f, 529.f}, {269.7f, 537.f},
    {260.8f, 567.f}, {258.f, 572.f}, {254.f, 21.f}, {247.f, 25.f}, {154.f, 737.f}, {150.3f, 739.5f},
    {148.4f, 742.1f}, {146.7f, 747.f}, {145.5f, 754.f}, {145.8f, 758.f}, {146.9f, 760.9f}, {149.f, 763.1f},
    {152.f, 765.f}, {201.f, 383.f}, {197.8f, 381.7f}, {187.f, 379.f}, {197.f, 680.f}, {197.8f, 684.1f},
    {199.3f, 688.f}, {202.3f, 693.9f}, {205.f, 698.f}, {251.f, 676.f}, {251.f, 673.f}, {192.f, 659.f},
    {193.7f, 662.9f}, {197.f, 665.7f}, {200.f, 666.7f}, {211.f, 668.f}, {160.f, 440.f}, {154.3f, 445.2f},
    {150.f, 451.f}, {146.f, 461.f}, {145.f, 467.f}, {199.f, 704.f}, {204.f, 705.9f}, {210.9f, 711.5f},
    {215.f, 714.f}, {189.f, 490.f}, {188.6f, 485.f}, {187.f, 481.f}, {125.f, 675.f}, {127.f, 673.f},
    {130.f, 25.f}, {124.f, 22.f}, {229.f, 762.f}, {229.4f, 759.f}, {231.f, 756.f}, {152.f, 764.f},
    {154.2f, 786.f}, {155.3f, 792.f}, {157.8f, 797.f}, {163.f, 802.6f}, {167.f, 805.2f}, {172.f, 807.2f},
    {184.f, 808.8f}, {194.f, 808.8f}, {203.f, 807.6f}, {207.f, 806.4f}, {215.f, 802.4f}, {218.7f, 799.f},
    {220.7f, 796.f}, {222.1f, 792.f}, {223.9f, 779.f}, {224.3f, 767.1f}, {225.6f, 764.8f}, {229.7f, 761.9f},
    {231.2f, 759.7f}, {230.8f, 749.f}, {229.7f, 744.f}, {227.2f, 739.3f}, {223.f, 736.f}, {152.f, 765.f},
    {153.f, 764.f}, {152.f, 764.f}, {0.f, 387.f}, {7.7f, 393.4f}, {20.f, 406.8f}, {31.6f, 415.5f},
    {34.1f, 419.f}, {36.6f, 427.f}, {39.4f, 445.f}, {42.6f, 461.f}, {49.3f, 486.f}, {53.5f, 498.f},
    {57.8f, 507.f}, {63.1f, 515.9f}, {67.f, 520.f}, {236.f, 27.f}, {245.f, 20.f}, {120.f, 586.f},
    {122.f, 586.f}, {126.f, 675.f}, {126.f, 673.f}, {160.f, 763.f}, {165.f, 778.f}, {166.7f, 784.9f},
    {167.9f, 787.5f}, {169.3f, 788.7f}, {172.f, 790.f}, {179.f, 791.4f}, {189.f, 790.2f}, {196.f, 791.2f},
    {199.f, 791.2f}, {205.f, 789.5f}, {207.7f, 788.1f}, {209.f, 786.7f}, {209.9f, 784.9f}, {213.5f, 771.f},
    {217.f, 763.f}, {23.f, 361.f}, {20.2f, 357.8f}, {18.1f, 352.f}, {16.5f, 349.4f}, {14.1f, 348.2f},
    {12.6f, 348.8f}, {11.6f, 350.2f}, {11.4f, 353.f}, {14.5f, 363.f}, {16.5f, 374.f}, {19.1f, 384.f},
    {19.4f, 386.7f}, {18.9f, 388.f}, {17.7f, 388.4f}, {15.9f, 387.9f}, {7.f, 382.7f}, {0.f, 382.f},
    {158.f, 203.f}, {153.1f, 191.f}, {149.5f, 178.f}, {149.f, 173.f}, {149.f, 152.f}, {175.f, 383.f},
    {184.8f, 380.6f}, {188.f, 379.f}, {151.f, 214.f}, {154.8f, 219.f}, {157.f, 224.f}, {158.7f, 231.f},
    {159.5f, 242.f}, {163.f, 249.f}, {250.f, 673.f}, {252.f, 675.f},};

constexpr Stroke kStrokes[] = {
    {0, 5, 3.4f, 205},
    {5, 12, 3.4f, 202},
    {17, 48, 3.4f, 187},
    {65, 2, 3.4f, 200},
    {67, 39, 6.7f, 186},
    {106, 8, 4.8f, 187},
    {114, 2, 3.4f, 203},
    {116, 4, 3.4f, 217},
    {120, 5, 3.4f, 188},
    {125, 34, 6.7f, 187},
    {159, 7, 3.4f, 190},
    {166, 19, 4.8f, 186},
    {185, 2, 4.8f, 187},
    {187, 10, 3.4f, 200},
    {197, 19, 4.8f, 187},
    {216, 4, 3.4f, 186},
    {220, 33, 6.7f, 186},
    {253, 2, 3.4f, 197},
    {255, 17, 6.7f, 186},
    {272, 6, 3.4f, 190},
    {278, 12, 3.4f, 202},
    {290, 11, 4.1f, 187},
    {301, 3, 4.1f, 186},
    {304, 3, 4.1f, 187},
    {307, 15, 6.7f, 186},
    {322, 6, 3.4f, 187},
    {328, 5, 3.4f, 200},
    {333, 18, 3.4f, 187},
    {351, 5, 3.4f, 215},
    {356, 11, 3.4f, 199},
    {367, 2, 3.4f, 225},
    {369, 5, 3.4f, 191},
    {374, 3, 4.1f, 194},
    {377, 3, 6.7f, 219},
    {380, 9, 3.4f, 188},
    {389, 5, 3.4f, 196},
    {394, 5, 3.4f, 189},
    {399, 23, 4.8f, 186},
    {422, 2, 3.4f, 224},
    {424, 9, 3.4f, 197},
    {433, 3, 3.4f, 189},
    {436, 5, 3.4f, 217},
    {441, 2, 3.4f, 189},
    {443, 5, 3.4f, 216},
    {448, 5, 3.4f, 192},
    {453, 4, 3.4f, 215},
    {457, 3, 4.1f, 195},
    {460, 2, 3.4f, 209},
    {462, 2, 3.4f, 226},
    {464, 3, 3.4f, 216},
    {467, 24, 4.8f, 186},
    {491, 3, 4.8f, 183},
    {494, 13, 3.4f, 187},
    {507, 2, 3.4f, 220},
    {509, 2, 9.6f, 187},
    {511, 2, 3.4f, 198},
    {513, 16, 3.4f, 192},
    {529, 17, 3.4f, 195},
    {546, 5, 3.4f, 200},
    {551, 3, 3.4f, 189},
    {554, 6, 3.4f, 191},
    {560, 2, 3.4f, 192},};
// clang-format on

// checked by the compiler: every stroke lies inside kPoints and has at least one segment
static_assert(std::ranges::all_of(kStrokes, [](const Stroke& s) {
    return s.count >= 2 && s.first + s.count <= std::size(kPoints);
}));

std::span<const Vec2> points(const Stroke& s)
{
    return std::span{kPoints}.subspan(s.first, s.count);
}
}  // namespace

namespace
{
// small deterministic random generator: the sketch looks the same every time it is drawn
struct SketchRng
{
    uint32_t state;
    float next()  // 0..1
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state & 0xffffff) / float(0xffffff);
    }
    float range(float a) { return (next() * 2.f - 1.f) * a; }  // -a..a
};

float polylineLength(std::span<const Vec2> p)
{
    float len = 0.f;
    for (size_t i = 0; i + 1 < p.size(); ++i)
        len += p[i].distance(p[i + 1]);
    return len;
}

// one hand-drawn pass over a polyline: shifted a little, wobbling sideways, overshooting at the ends.
// from / to (0..1) draw only a part of the line (used for the soft shading strokes).
void sketchPass(DrawNode* d, std::span<const Vec2> p, SketchRng& rng, float thickness, const Color& c,
                float wobble, float overshoot, Vec2 offset, float from = 0.f, float to = 1.f)
{
    const float total = polylineLength(p);
    if (total <= 0.f)
        return;
    const float phase = rng.next() * 6.2832f;
    const float freq  = 6.2832f / std::max(60.f, rng.next() * 160.f + 60.f);  // one wave every 60..220 units
    auto pointAt = [&](size_t i, float dist) {
        // normal of the polyline at point i
        const Vec2 a = p[i == 0 ? 0 : i - 1], b = p[i + 1 < p.size() ? i + 1 : i];
        Vec2 dir     = b - a;
        if (dir.lengthSquared() < 1e-6f)
            dir = Vec2(1.f, 0.f);
        dir.normalize();
        const Vec2 n = Vec2(-dir.y, dir.x);
        return p[i] + offset + n * (wobble * std::sin(dist * freq + phase) + rng.range(wobble * 0.25f));
    };
    std::vector<Vec2> q;
    q.reserve(p.size() + 2);
    float dist = 0.f;
    for (size_t i = 0; i < p.size(); ++i)
    {
        if (i > 0)
            dist += p[i - 1].distance(p[i]);
        const float t = dist / total;
        if (t >= from && t <= to)
            q.push_back(pointAt(i, dist));
    }
    if (q.size() < 2)
        return;
    // pencil lines run a bit past their end points
    if (overshoot > 0.f)
    {
        Vec2 s = q[0] - q[1], e = q.back() - q[q.size() - 2];
        if (s.lengthSquared() > 1e-6f)
            q.insert(q.begin(), q[0] + s.getNormalized() * (overshoot * (0.4f + rng.next())));
        if (e.lengthSquared() > 1e-6f)
            q.push_back(q.back() + e.getNormalized() * (overshoot * (0.4f + rng.next())));
    }
    for (size_t i = 0; i + 1 < q.size(); ++i)
        d->drawSegment(q[i], q[i + 1], thickness, c);
}

// old look: one clean line per stroke
void drawClean(DrawNode* d)
{
    for (const auto& s : kStrokes)
    {
        const float g = s.grey / 255.f;
        const Color c(g, g, 1.f, 1.f);
        // single segments with round ends: the round caps close the joints of the polyline smoothly
        const auto p = points(s);
        for (size_t i = 0; i + 1 < p.size(); ++i)
            d->drawSegment(p[i], p[i + 1], s.thickness, c);
    }
}

// sketch look: every stroke is drawn 2-3 times with thin, slightly wobbly pencil lines that overshoot,
// long contours get an extra soft shading line beside them
void drawSketch(DrawNode* d)
{
    uint32_t index = 0;
    for (const auto& s : kStrokes)
    {
        ++index;
        const auto p     = points(s);
        const float len  = polylineLength(p);
        const float g    = s.grey / 255.f;
        SketchRng rng{0x9e3779b9u ^ (index * 2654435761u)};
        const int passes = s.thickness > 4.5f ? 3 : 2;
        const float thin = std::clamp(s.thickness * 0.55f, 1.6f, 3.f);
        for (int k = 0; k < passes; ++k)
        {
            const float a = k == 0 ? 0.95f : 0.6f;
            const Color c(g, g, 1.f, a);
            sketchPass(d, p, rng, k == 0 ? thin : thin * 0.8f, c, k == 0 ? 1.2f : 2.6f,
                       std::min(9.f, len * 0.08f), Vec2(rng.range(2.5f), rng.range(2.5f)));
        }
        if (len > 140.f)  // shading: a faint broken line next to long contours
        {
            const Color c(g, g, 1.f, 0.3f);
            const float from = 0.15f + rng.next() * 0.15f;
            sketchPass(d, p, rng, thin * 0.7f, c, 3.5f, 0.f, Vec2(rng.range(6.f), rng.range(6.f)), from,
                       from + 0.35f + rng.next() * 0.25f);
        }
    }
}

// ---- simple unisex figure (a loose mannequin sketch, no anatomy details) --------------------------------
// Control points in image coordinates (379 x 811, y down) of the right half of the figure (seen from the
// front), from the neck around the arm and down the outer leg to the crotch. The left half is mirrored at
// x = 190. The figure keeps the old proportions so the equipment slots still point at the right places.
constexpr float kMirrorX = 380.f;
constexpr Vec2 kUnisexHalf[] = {
    {207.f, 112.f}, {208.f, 140.f},                                   // neck
    {238.f, 152.f}, {270.f, 164.f}, {290.f, 186.f},                   // shoulder
    {299.f, 235.f}, {311.f, 295.f}, {325.f, 355.f}, {338.f, 408.f},   // outer arm
    {352.f, 428.f}, {362.f, 452.f}, {356.f, 472.f}, {342.f, 476.f}, {332.f, 462.f},  // hand
    {322.f, 418.f}, {305.f, 355.f}, {290.f, 295.f}, {276.f, 240.f},   // inner arm up to the armpit
    {270.f, 275.f}, {262.f, 325.f}, {260.f, 360.f},                   // flank, slight waist
    {270.f, 405.f}, {272.f, 445.f},                                   // hip
    {266.f, 505.f}, {257.f, 565.f}, {249.f, 625.f}, {244.f, 670.f}, {238.f, 725.f}, {232.f, 760.f},  // outer leg
    {240.f, 780.f}, {236.f, 795.f}, {207.f, 798.f}, {199.f, 786.f},   // foot
    {201.f, 758.f}, {205.f, 700.f}, {207.f, 640.f}, {205.f, 565.f}, {199.f, 490.f}, {190.f, 452.f},  // inner leg
};
constexpr Vec2 kHeadCenter{190.f, 60.f};
constexpr float kHeadRx = 40.f, kHeadRy = 53.f;

Vec2 toNode(Vec2 image) { return Vec2(image.x, bodyshape::kBodyHeight - image.y); }

// Catmull-Rom through the control points, `steps` points per section
std::vector<Vec2> smooth(std::span<const Vec2> c, int steps)
{
    std::vector<Vec2> out;
    if (c.size() < 2)
        return out;
    for (size_t i = 0; i + 1 < c.size(); ++i)
    {
        const Vec2 p0 = c[i == 0 ? 0 : i - 1], p1 = c[i], p2 = c[i + 1], p3 = c[i + 2 < c.size() ? i + 2 : i + 1];
        for (int k = 0; k < steps; ++k)
        {
            const float t = k / float(steps), t2 = t * t, t3 = t2 * t;
            out.push_back((p1 * 2.f + (p2 - p0) * t + (p0 * 2.f - p1 * 5.f + p2 * 4.f - p3) * t2 +
                           (p1 * 3.f - p0 - p2 * 3.f + p3) * t3) *
                          0.5f);
        }
    }
    out.push_back(c.back());
    return out;
}

// draws a long line as several loose pieces that overlap a little, like quick pencil strokes
void sketchLong(DrawNode* d, const std::vector<Vec2>& line, SketchRng& rng, const Color& c, float thickness)
{
    size_t start = 0;
    while (start + 1 < line.size())
    {
        size_t end   = start;
        float length = 0.f;
        const float want = 110.f + rng.next() * 90.f;
        while (end + 1 < line.size() && length < want)
        {
            length += line[end].distance(line[end + 1]);
            ++end;
        }
        const std::span<const Vec2> piece{line.data() + start, end - start + 1};
        sketchPass(d, piece, rng, thickness, c, 1.5f, 7.f, Vec2(rng.range(1.5f), rng.range(1.5f)));
        if (rng.next() < 0.6f)  // second, lighter stroke over some of the pieces
            sketchPass(d, piece, rng, thickness * 0.8f, Color(c.r, c.g, c.b, c.a * 0.5f), 2.5f, 5.f,
                       Vec2(rng.range(3.f), rng.range(3.f)));
        start = end > start + 2 ? end - 2 : end;  // pieces overlap by a few points
    }
}

void drawUnisex(DrawNode* d)
{
    SketchRng rng{0x2545f491u};
    const Color c(0.75f, 0.75f, 1.f, 0.95f);  // same bluish pencil as the traced figure
    const float thickness = 3.4f;

    const auto right = smooth(kUnisexHalf, 6);
    std::vector<Vec2> half, mirrored;
    for (const auto& v : right)
    {
        half.push_back(toNode(v));
        mirrored.push_back(toNode(Vec2(kMirrorX - v.x, v.y)));
    }
    sketchLong(d, half, rng, c, thickness);
    sketchLong(d, mirrored, rng, c, thickness);

    // head: a slightly open oval, drawn twice
    for (int k = 0; k < 2; ++k)
    {
        std::vector<Vec2> oval;
        const float a0 = rng.next() * 6.2832f, span = 6.2832f * (k == 0 ? 1.06f : 0.7f);
        for (int i = 0; i <= 40; ++i)
        {
            const float a = a0 + span * i / 40.f;
            oval.push_back(toNode(kHeadCenter + Vec2(std::cos(a) * kHeadRx, std::sin(a) * kHeadRy)));
        }
        sketchPass(d, oval, rng, k == 0 ? thickness : thickness * 0.8f, Color(c.r, c.g, c.b, k == 0 ? c.a : c.a * 0.5f),
                   1.5f, 0.f, Vec2(rng.range(2.f), rng.range(2.f)));
    }
}
}  // namespace

namespace bodyshape
{
void draw(DrawNode* d, [[maybe_unused]] bool background)  // white background is switched off for now
{
    if (!d)
        return;
//    if (background)
//        d->drawSolidRect(Vec2::zero, Vec2(kBodyWidth, kBodyHeight), Color(1.f, 1.f, 1.f, 1.f));
    switch (kBodyStyle)
    {
    case BodyStyle::Clean: drawClean(d); break;
    case BodyStyle::Sketch: drawSketch(d); break;
    case BodyStyle::Unisex: drawUnisex(d); break;
    }
}

DrawNode* create(bool background)
{
    auto* d = DrawNode::create();
    if (!d)
        return nullptr;
    d->setAnchorPoint(Vec2::zero);
    d->setContentSize(Vec2(kBodyWidth, kBodyHeight));
    draw(d, background);
    return d;
}
}  // namespace bodyshape
