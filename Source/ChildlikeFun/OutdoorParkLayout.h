#pragma once

#include "Math/Vector.h"

namespace OutdoorParkLayout
{
constexpr double HalfWidth = 31000;
constexpr double HalfDepth = 28600;
constexpr double EntryGateX = -18800;
constexpr double RingRadius = 6500;
constexpr double TerrainStart = 35000;
inline const FVector FerrisEntryPath[] = {
    {-2450,-369,0}, {-2270,-408,0}, {-2270,-847,0}, {-1455,-847,0},
    {-1455,-623,0}, {-2260,-623,0}, {-2260,-382,0}, {-1440,-382,0}, {-1280,-239,0}
};
inline const FVector FerrisExitPath[] = {
    {-1270,691,0}, {-2050,691,0}, {-2260,401,0}, {-2530,115,0}, {-2500,-375,0}
};
inline const FVector WoodlandTrail[] = {
    {-12600,8795,0}, {-12910,9360,0}, {-13400,9740,0}, {-14200,10020,0}, {-15100,10054,0},
    {-16020,9640,0}, {-16880,9110,0}, {-17320,8250,0}, {-17480,7220,0},
    {-17200,6280,0}, {-16820,5500,0}, {-16100,4890,0}, {-15400,4430,0},
    {-14600,4190,0}, {-13980,3830,0}, {-13580,3350,0}, {-12910,3134,0}
};
inline const FVector BumperEntryPath[] = {
    {-1210,-316,0}, {-1520,-374,0}, {-1520,-911,0}, {-1025,-911,0},
    {-1025,-620,0}, {-1510,-620,0}, {-1510,-176,0}, {-1110,-148,0}, {-1020,-86,0}
};
inline const FVector BumperExitPath[] = {
    {-1040,727,0}, {-1420,727,0}, {-1650,489,0}, {-1700,25,0}, {-1570,-306,0}, {-1210,-316,0}
};
inline const FVector FamilyPromenade[] = {
    {-12910,3134,0}, {-12820,2450,0}, {-12450,1810,0}, {-11650,1260,0}, {-11650,250,0},
    {-11660,-850,0}, {-11560,-1600,0}, {-11130,-2300,0}, {-10950,-3200,0}, {-10980,-4150,0},
    {-11190,-5040,0}, {-11820,-5950,0}, {-12110,-6750,0}, {-11880,-7350,0}, {-11480,-7595,0}
};
inline const FVector GardenAvenue[] = {
    FamilyPromenade[14], {-11610,-8400,0}, {-11230,-9210,0}, {-10430,-9590,0}, {-9540,-9560,0},
    {-8670,-9250,0}, {-7890,-8880,0}, {-6900,-8720,0}, {-5850,-8740,0}, {-4870,-9060,0},
    {-4140,-9610,0}, {-3910,-10645,0}
};
inline const FVector ThrillAvenue[] = {
    GardenAvenue[11], {-3500,-9980,0}, {-3430,-9060,0}, {-2830,-8320,0}, {-1840,-8050,0},
    {-720,-8070,0}, {440,-8390,0}, {1550,-8760,0}, {2690,-8900,0}, {3690,-9260,0},
    {4520,-9780,0}, {5170,-10445,0}
};
constexpr int32 ParadeSections = 192;
constexpr int32 ParadeTheatreSection = 117;
constexpr int32 ParadeWaterGardenSection = 37;
constexpr double ParadeHalfWidth = 426;
inline FVector ParadePoint(int32 Section)
{
    const double Angle = (Section % ParadeSections) * UE_DOUBLE_TWO_PI / ParadeSections;
    return FVector(26700 * FMath::Cos(Angle),24500 * FMath::Sin(Angle),0);
}
inline const FVector ParadeWestLink[] = {
    ParadePoint(96), {-25200,0,0}, {-23450,0,0}, {EntryGateX-2630,0,0}
};
inline const FVector ParadeNorthLink[] = {
    ParadePoint(63), {-13310,20030,0}, {-14200,17740,0}, {-14320,15730,0}, {-13440,13880,0},
    {-13220,12310,0}, {-13930,11080,0}, WoodlandTrail[3]
};
inline const FVector ParadeEastLink[] = {
    ParadePoint(9), {22700,6890,0}, {20060,5440,0}, {17570,4670,0},
    {14660,4640,0}, {12080,4910,0}, {10070,5780,0}, {8870,6980,0}
};
inline const FVector ParadeSouthLink[] = {
    ParadePoint(154), {8000,-21500,0}, {6910,-19400,0}, {5850,-17450,0}, {5500,-15100,0},
    {5160,-13230,0}, {4700,-11920,0}, {5170,-10445,0}
};
inline const FVector CarouselStairs[] = {
    {601,1119,0}, {-374,1119,305}, {-430,1119,305}, {-430,940,305},
    {-442,940,305}, {533,940,610}, {531,560,610}
};
inline const FVector CoasterPromenade[] = {
    {449,8072,0}, {1180,8050,0}, {2020,8110,0}, {2950,8160,0}, {3950,8090,0},
    {4920,8030,0}, {5790,8120,0}, {6570,8350,0}, {7340,8540,0}, {8110,8450,0},
    {8550,8030,0}, {8750,7540,0}, {8870,6980,0}
};
}
