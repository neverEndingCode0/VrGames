#pragma once

#include "Math/Vector.h"

namespace OutdoorParkLayout
{
inline const FVector CarouselGround(-9900,-7300,0);
inline const FVector DropTowerGround(16400,380,0);
inline const FVector DropTowerWalkup[] = {
    DropTowerGround+FVector(-2910,-920,0), DropTowerGround+FVector(-2250,-765,0),
    DropTowerGround+FVector(-1635,-430,0), DropTowerGround+FVector(-1365,-125,0),
    DropTowerGround+FVector(-1040,0,0)
};
inline const FVector DropTowerSeatEye = DropTowerGround+FVector(-315,0,326);
constexpr double DropTowerHeight = 5200;
constexpr double DropTowerGravity = 981;
constexpr double DropTowerBrakeDistance = 1480;
constexpr double DropTowerFreeDropDistance = DropTowerHeight-DropTowerBrakeDistance;
inline const double DropTowerFreeFallSeconds = FMath::Sqrt(2*DropTowerFreeDropDistance/DropTowerGravity);
inline const double DropTowerEntryVelocity = DropTowerGravity*DropTowerFreeFallSeconds;
inline const double DropTowerBrakeSeconds = 2*DropTowerBrakeDistance/DropTowerEntryVelocity;
constexpr double DropTowerLoadingTime = .95;
constexpr double DropTowerLiftTime = 11;
constexpr double DropTowerLiftEnd = DropTowerLoadingTime+DropTowerLiftTime;
constexpr double DropTowerReleaseTime = DropTowerLiftEnd+4;
constexpr double DropTowerUnloadTime = .8;
constexpr double DropTowerOpenRestraint = 72;
inline const FVector GiantPendulumGround(11700,-5200,0);
inline const FVector GiantPendulumQueue[] = {
    GiantPendulumGround + FVector(-2870,1300,0),
    GiantPendulumGround + FVector(-2340,1310,0),
    GiantPendulumGround + FVector(-1820,1150,0),
    GiantPendulumGround + FVector(-1490,965,0),
    GiantPendulumGround + FVector(-1490,630,0),
    GiantPendulumGround + FVector(-1490,190,0),
    GiantPendulumGround + FVector(-1320,32,0),
    GiantPendulumGround + FVector(-1100,32,0)
};
constexpr double GiantPendulumDeckTop = 108;
constexpr double GiantPendulumGondolaRest = 230;
constexpr double GiantPendulumSwingAngle = 52;
constexpr double HalfWidth = 31000;
constexpr double HalfDepth = 28600;
inline const FVector PlazaArrival(-2080,0,0);
inline const FVector PlazaFountainApproach(-1050,-525,0);
inline constexpr const TCHAR* RideNames[] = {TEXT("过山车"), TEXT("摩天轮"), TEXT("激流勇进"), TEXT("碰碰车"),
    TEXT("旋转木马"), TEXT("飞椅"), TEXT("海盗船"), TEXT("大摆锤"), TEXT("跳楼机")};
constexpr double PlazaPavingHeight = 33;
constexpr double FountainWalkRadius = 681;
constexpr double EntryGateX = -18800;
inline const FVector EntryArrival(EntryGateX-2160,0,0);
constexpr double RingRadius = 6500;
constexpr double TerrainStart = 35000;
constexpr double EastGardenLinkAngle = -UE_PI/10;
inline const FVector EastGardenLinkStart = FVector(FMath::Cos(EastGardenLinkAngle),FMath::Sin(EastGardenLinkAngle),0)
    * (RingRadius+120*FMath::Sin(2*EastGardenLinkAngle));
inline const FVector EastGardenLink[] = {
    EastGardenLinkStart, {7010,-2080,0}, {8240,-2590,0}, {9620,-2630,0},
    {10850,-2250,0}, {12070,-1710,0}, {12710,-1060,0}, DropTowerWalkup[0]
};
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
constexpr double BumperDrivingFloorZ = 37;
constexpr double BumperContactGridZ = 483;
constexpr double BumperWallX = 678;
constexpr double BumperGateHalfWidth = 219;
constexpr double BumperRailHalfDepth = 13;
constexpr double BumperWallY = 1101;
constexpr double BumperRimRadius = 50;
constexpr double BumperRimHalfSpan = 39;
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
inline const FVector FlightChairCenter(-1700,-10300,0);
inline const FVector FlightChairWalkup[] = {
    GardenAvenue[11], FlightChairCenter+FVector(-1920,-300,0),
    FlightChairCenter+FVector(-1670,-186,0), FlightChairCenter+FVector(-1510,0,0)
};
inline const FVector FlightChairShelter = FlightChairCenter+FVector(-1150,-1090,0);
inline const FVector FlightChairGardenLoop[] = {
    FlightChairWalkup[0], FlightChairCenter+FVector(-2460,-805,0),
    FlightChairCenter+FVector(-2270,-1375,0), FlightChairCenter+FVector(-1890,-1570,0),
    FlightChairCenter+FVector(-1560,-1440,0), FlightChairCenter+FVector(-1540,-1050,0),
    FlightChairCenter+FVector(-1650,-643,0), FlightChairWalkup[2]
};
inline const FVector FlightChairShelterPath[] = {
    FlightChairGardenLoop[5], FlightChairShelter+FVector(-225,40,0), FlightChairShelter+FVector(-76,40,0)
};
constexpr int32 FlightChairBoardingSeat = 8;
constexpr double FlightChairRise = 166;
constexpr double FlightChairLoadingSeconds = .88;
constexpr double FlightChairTurnSeconds = 18;
constexpr double FlightChairUnloadSeconds = .77;
constexpr double FlightChairDuration = FlightChairLoadingSeconds+FlightChairTurnSeconds+FlightChairUnloadSeconds;
inline const FVector ThrillAvenue[] = {
    GardenAvenue[11], {-3500,-9980,0}, {-3430,-9060,0}, {-2830,-8320,0}, {-1840,-8050,0},
    {-720,-8070,0}, {440,-8390,0}, {1550,-8760,0}, {2690,-8900,0}, {3690,-9260,0},
    {4520,-9780,0}, {5170,-10445,0}
};
inline const FVector ThrillPromenade[] = {
    ThrillAvenue[11], {5100,-9580,0}, {5320,-8710,0}, {5770,-7980,0},
    {6510,-7480,0}, {7360,-7140,0}, {8050,-6570,0}, {8290,-5820,0},
    {8315,-5045,0}, {8470,-4360,0}, GiantPendulumQueue[0]
};
inline const FVector PirateGround(7150,-9900,0);
inline const FVector PirateWalkup[] = {
    ThrillAvenue[11], {5490,-10395,0}, {5760,-10292,0}, {6010,-10312,0}
};
inline const FVector PirateExitPath[] = {
    PirateGround+FVector(-950,808,0), {5980,-9092,0}, {5770,-8960,0},
    {5540,-8845,0}, ThrillPromenade[2]
};
inline const FVector ThrillOverlookAlong = (ThrillPromenade[7]-ThrillPromenade[5]).GetSafeNormal2D();
inline const FVector ThrillOverlookNormal = FVector::CrossProduct(ThrillOverlookAlong,FVector::UpVector);
inline const FVector ThrillOverlookCenter = ThrillPromenade[6]+ThrillOverlookNormal*755;
inline const FVector ThrillOverlookPath[] = {
    ThrillPromenade[5], ThrillOverlookCenter-ThrillOverlookAlong*450,
    ThrillOverlookCenter+ThrillOverlookAlong*385, ThrillPromenade[7]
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
constexpr int32 ParadeMarketSection = 106;
inline const FVector ParadeMarketOrigin = ParadePoint(ParadeMarketSection);
inline const FVector ParadeMarketAlong = (ParadePoint(ParadeMarketSection+1)-ParadePoint(ParadeMarketSection-1)).GetSafeNormal2D();
inline const FVector ParadeMarketIn = FVector::CrossProduct(FVector::UpVector,ParadeMarketAlong);
inline FVector MarketPoint(double Depth, double Along, double Z = 0)
{
    return ParadeMarketOrigin + ParadeMarketIn*Depth + ParadeMarketAlong*Along + FVector(0,0,Z);
}
inline const FVector ParadeMarketPath[] = {
    ParadePoint(ParadeMarketSection-3), MarketPoint(570,-1730), MarketPoint(930,-1440),
    MarketPoint(930,1440), MarketPoint(570,1730), ParadePoint(ParadeMarketSection+3)
};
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
inline const FVector EastLakeCenter(10920,2520,17);
inline const FVector EastLakeTowerPath[] = {
    {7820,2580,0}, {8360,2570,0}, {8700,2440,0}, {8870,1750,0},
    {9460,1110,0}, {10170,810,0}, {10930,785,0}, {11820,870,0},
    {12550,1240,0}, {13150,1360,0}, {13520,790,0}, {13650,110,0}, DropTowerWalkup[0]
};
inline const FVector EastLakeWheelPath[] = {
    EastLakeTowerPath[2], {8720,3290,0}, {9180,4010,0}, {9890,4290,0},
    {10680,4300,0}, {11410,4470,0}, ParadeEastLink[5]
};
inline const FVector EastLakeBoardwalk[] = {
    EastLakeTowerPath[6], {10930,1225,0}, {10930,1855,0}
};
inline const FVector EastOverlookHeading = (ParadeEastLink[4]-ParadeEastLink[2]).GetSafeNormal2D();
inline const FVector EastOverlookNormal = FVector::CrossProduct(EastOverlookHeading,FVector::UpVector);
inline const FVector EastOverlookCenter = ParadeEastLink[3] + EastOverlookNormal*725;
inline const FVector EastOverlookAccess[] = {
    ParadeEastLink[3]-EastOverlookHeading*660,
    ParadeEastLink[3]-EastOverlookHeading*440+EastOverlookNormal*480,
    EastOverlookCenter-EastOverlookHeading*470,
    EastOverlookCenter+EastOverlookHeading*470,
    ParadeEastLink[3]+EastOverlookHeading*470+EastOverlookNormal*480,
    ParadeEastLink[3]+EastOverlookHeading*670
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
