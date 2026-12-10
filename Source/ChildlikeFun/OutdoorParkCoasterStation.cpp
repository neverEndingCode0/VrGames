#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildCoasterLoadingCanopy(FVector Station)
{
    const auto At = [&](double X,double Y,double Z) { return Station+FVector(X,Y,Z); };
    const auto RoofHeight = [](double Y) { return 395+(325-Y)*.25; };
    Box(EColor::Concrete,At(0,0,5),{1380,710,12});
    Box(EColor::Asphalt,At(0,0,12),{1380,224,10});
    for (double Side : {-1.0,1.0})
    {
        RoundedBox(EColor::Paving,At(0,Side*236,12),{1380,238,24});
        Box(EColor::Concrete,At(0,Side*119,14),{1380,15,28});
        // Segmented nosing sits flush with the guide line and overhangs the concrete lip.
        for (int32 Panel = 0; Panel < 10; ++Panel)
        {
            const double X = -598.5+133*Panel;
            Box(EColor::CoasterGrip,At(X,Side*125,28.6),{131.5,29,2.6});
            Box(EColor::Steel,At(X,Side*111,26.7),{131.5,2.1,5.7});
            for (double End : {-57.0,57.0})
            {
                Disk(EColor::Steel,At(X+End,Side*132,30.0),1.6,.5);
            }
        }

        for (double X : {-624.0,0.0,624.0})
        {
            const double Y = Side*291;
            RoundedBox(EColor::Concrete,At(X,Y,27),{47,47,29});
            Box(EColor::Steel,At(X,Y,43),{39,39,5});
            RoundedBox(EColor::Teal,At(X,Y,222),{23,23,353});
            Box(EColor::Steel,At(X,Side*278,63),{31,3.5,35});
            Box(EColor::Steel,At(X,Side*277,381),{38,4,34});
            for (double BoltX : {-14.0,14.0})
            {
                Tube(EColor::Steel,At(X+BoltX,Side*274,377),At(X+BoltX,Side*280,377),4);
            }
            for (double BoltX : {-13.0,13.0})
            {
                for (double BoltY : {-13.0,13.0})
                {
                    Disk(EColor::Steel,At(X+BoltX,Y+BoltY,47),2.8,4);
                }
            }
            Beam(EColor::Teal,At(X,Y,332),At(X,Side*223,402),13);
        }
        Beam(EColor::Teal,At(-697,Side*291,396),At(697,Side*291,396),26);
        for (double Y : {109.0,198.0,270.0,351.0})
        {
            Box(EColor::Steel,At(0,Side*Y,RoofHeight(Y)-10),{1398,11,12});
        }
        const FRotator Slope(0,0,Side*14);
        Box(EColor::Coral,At(0,Side*220,RoofHeight(220)+4),{1438,305,17},Slope);
        Box(EColor::CoasterSoffit,At(0,Side*220,RoofHeight(220)-6),{1428,302,5},Slope);
        Box(EColor::Cream,At(0,Side*366,RoofHeight(366)),{1443,11,19});
        // The formed eave drains toward the far columns and keeps the walk-up clear.
        const double Eave = RoofHeight(366);
        Box(EColor::Steel,At(0,Side*373,Eave-10),{1442,16,3});
        Box(EColor::CoasterQueueRoof,At(0,Side*381,Eave-5),{1442,3.7,12});
        for (double X : {-626.0,625.0})
        {
            for (double End : {-17.0,17.0})
            {
                Box(EColor::Steel,At(X+End,Side*371,Eave-12),{4,24,5});
            }
        }
        for (int32 Seam = 0; Seam < 22; ++Seam)
        {
            Box(EColor::Steel,At(-695+66*Seam,Side*220,RoofHeight(220)+13),{2.7,299,4},Slope);
            Box(EColor::Cream,At(-695+66*Seam,Side*220,RoofHeight(220)-9),{1.6,296,2},Slope);
        }
    }
    // The raised ridge sheds rain over the open daylight strip on either side.
    for (double X : {-622.0,-315.0,0.0,315.0,622.0})
    {
        for (double Side : {-1.0,1.0})
        {
            Beam(EColor::Teal,At(X,Side*291,406),At(X,Side*63,462),14);
            Tube(EColor::Steel,At(X,Side*63,462),At(X,Side*63,523),7);
        }
        Beam(EColor::Steel,At(X,-291,377),At(X,291,377),11);
        Beam(EColor::Teal,At(X,-68,519),At(X,68,519),11);
        for (double Side : {-1.0,1.0})
        {
            Beam(EColor::Steel,At(X,Side*179,380),At(X,Side*113,448),7);
        }
    }
    for (double Side : {-1.0,1.0})
    {
        Box(EColor::Coral,At(0,Side*57,529),{1415,120,9},FRotator(0,0,Side*7));
        Box(EColor::Cream,At(0,Side*115,522),{1425,8,11});
    }
    Box(EColor::Gold,At(0,0,537),{1420,19,7});

    CoasterDispatchSign = Sign(At(355,-211,274),TEXT("可以登车"),FRotator(0,180,0),.81);
    CoasterDispatchSign->SetTextRenderColor(FColor(211,246,218));
    Tube(EColor::Steel,At(355,-277,274),At(355,-219,274),7);
    const FVector Beacon = At(332,-318,278);
    Tube(EColor::Steel,At(337,-291,304),At(337,-318,304),6);
    RoundedBox(EColor::Steel,Beacon,{19,23,62});
    Box(EColor::Steel,Beacon+FVector(0,0,41),{6,7,25});
    const FLinearColor LensColors[] = {{.20f,1.0f,.50f}, {1.0f,.57f,.09f}, {1.0f,.16f,.10f}};
    for (int32 Lamp = 0; Lamp < UE_ARRAY_COUNT(CoasterDispatchLamps); ++Lamp)
    {
        const FVector Lens = Beacon+FVector(-9,0,(Lamp-1)*17);
        Tube(EColor::Asphalt,Lens,Lens-FVector(5,0,0),14);
        if (auto* Glow = PlaceSceneryProp(ParkRoot,TEXT("/Engine/BasicShapes/Sphere"),
            Lens-FVector(5.5,0,0),0,1))
        {
            Glow->SetRelativeScale3D({.035,.102,.102});
            Glow->SetCastShadow(false);
            if (LightSurface)
            {
                auto* Finish = UMaterialInstanceDynamic::Create(LightSurface,Glow);
                Finish->SetVectorParameterValue(TEXT("Tint"),LensColors[Lamp]);
                Glow->SetMaterial(0,Finish);
            }
            Glow->SetVisibility(Lamp==int32(CoasterDispatch));
            CoasterDispatchLamps[Lamp] = Glow;
        }
    }
}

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
    Box(EColor::CoasterQueueRoof, At(5,-591,336), {1388,520,5}, FRotator(0,0,-8.45));
    Tube(EColor::Steel,At(-638,-804,284),At(655,-804,284),2.8);
    for (double X : {-639.0,-205.0,225.0,653.0})
    {
        RoundedBox(EColor::Steel,At(X,-806,273),{19,12,16});
        Tube(EColor::Steel,At(X,-804,281),At(X,-738,303),2.8);
    }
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
