#include "OutdoorParkMode.h"

void AOutdoorParkMode::BuildCoasterStationFront(FVector Station)
{
    const auto At = [&](double X, double Y, double Z)
    {
        return Station + FVector(X, Y, Z);
    };

    // The main roof protects the loading deck. A lower canopy covers the waiting lanes.
    Box(EColor::Concrete, At(-9,-596,9), {1390,491,18});
    Box(EColor::Paving, At(-9,-596,19), {1386,487,3});
    Box(EColor::Paving, At(-800,-596,19), {220,487,3});
    Box(EColor::Paving, At(-800,-378,16), {220,266,4});
    for (double X : {-639.0,-205.0,225.0,653.0})
    {
        RoundedBox(EColor::Concrete, At(X,-817,39), {47,47,39});
        Box(EColor::Teal, At(X,-817,174), {16,22,254});
        Beam(EColor::Teal, At(X,-817,292), At(X,-319,366), 13);
        Beam(EColor::Steel, At(X,-817,252), At(X,-724,306), 8);
        Disk(EColor::Steel, At(X,-606,325), 17, 9);
        Disk(EColor::IvoryLight, At(X,-606,319), 13, 5);
    }
    Box(EColor::Teal, At(5,-591,346), {1398,522,16}, FRotator(0,0,-8.45));
    Box(EColor::Steel, At(5,-848,307), {1398,7,20});
    Beam(EColor::Teal, At(-690,-819,298), At(698,-819,298), 14);
    for (int32 Index = 0; Index < 25; ++Index)
    {
        const double X = -661 + Index * 55.5;
        Beam(EColor::Cream, At(X,-848,315), At(X,-332,392), 2.4);
    }

    // Switchbacks terminate at alternate ends, with a clear transfer aisle at the west end.
    Fence(At(-665,-796,21), At(632,-796,21), 103);
    Fence(At(648,-796,21), At(648,-366,21), 103);
    Fence(At(-492,-655,21), At(484,-655,21), 103);
    Fence(At(-647,-506,21), At(482,-506,21), 103);
    for (double Mark : {-582.0,-438.0,-294.0,-150.0,-6.0,138.0,282.0,426.0,570.0})
    {
        Box(EColor::Cream, At(Mark,-729,21.5), {44,7,1});
        Box(EColor::Gold, At(Mark,-373,25), {53,11,2});
    }
    const FVector Queue[] = {
        At(-854,-266,0), At(-854,-724,0), At(566,-724,0), At(566,-580,0),
        At(-720,-580,0), At(-720,-248,0)
    };
    RegisterParkFootpath(Queue, 42);

    // Operator booth faces the dispatch track, with a counter and split glazing.
    RoundedBox(EColor::Concrete, At(532,245,56), {185,137,66});
    Box(EColor::Sand, At(532,245,155), {180,134,162});
    Box(EColor::Wood, At(533,243,245), {208,167,15});
    Box(EColor::Steel, At(532,176,167), {151,8,72});
    for (double X : {495.0,568.0})
    {
        Box(EColor::Glazing, At(X,170,168), {67,5,59});
    }
    Box(EColor::Wood, At(532,165,128), {164,21,8});
    Box(EColor::Steel, At(458,181,118), {26,20,10});
    Disk(EColor::Coral, At(458,180,125), 4, 6);
    for (double X : {-438.0,-2.0,438.0})
    {
        const FVector Socket = At(X,-312,28);
        RoundedBox(EColor::Steel, Socket, {38,28,8});
        for (double Offset : {-11.0,11.0})
        {
            Disk(EColor::Concrete, Socket + FVector(Offset,0,6), 2.9, 4);
        }
        Beam(EColor::Steel, At(X,-294,351), At(X,-96,393), 7);
    }

    Box(EColor::Teal, At(-663,-449,271), {21,283,78});
    Box(EColor::Gold, At(-675,-449,312), {12,289,9});
    Sign(At(-682,-449,272), TEXT("过山车"));
    Box(EColor::Steel, At(-659,-449,91), {9,9,135});
    RideEntranceLabels[1] = Sign(At(-666,-449,158), TEXT("登车区"));
    Sign(At(-677,-754,162), TEXT("排队入口"));
    Sign(At(592,330,158), TEXT("出口"), FRotator(0,90,0));
}
