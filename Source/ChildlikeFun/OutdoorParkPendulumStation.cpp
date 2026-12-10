#include "OutdoorParkMode.h"
#include "SceneryProp.h"
#include "OutdoorParkLayout.h"

#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOutdoorParkMode::BuildPendulumLandscape(FVector Center)
{
    // The back of the enclosure has a maintenance apron and a planted verge.
    for (int32 Bay = 0; Bay < 8; ++Bay)
    {
        const double X = -786 + Bay*224;
        Box(EColor::Concrete,Center+FVector(X,-1670,12),{222,180,16});
        Box(EColor::Steel,Center+FVector(X,-1597,21),{222,14,3});
        if (Bay % 3 == 1)
        {
            for (int32 Slot = -3; Slot <= 3; ++Slot)
            {
                Box(EColor::Concrete,Center+FVector(X+Slot*20,-1597,23),{6,12,2});
            }
        }
    }
    for (int32 Bay = 0; Bay < 11; ++Bay)
    {
        const double Y = -1576 + (Bay+.5)*287;
        Box(EColor::Concrete,Center+FVector(973,Y,12),{150,285,16});
        RoundedBox(EColor::Steel,Center+FVector(1049,Y,19),{14,283,17});
    }

    GardenBed(Center+FVector(-590,-2055,5),{472,207},FRotator(0,12,0),781,true);
    GardenBed(Center+FVector(342,-2180,5),{409,270},FRotator(0,-21,0),613,false);
    GardenBed(Center+FVector(1460,-1250,5),{370,221},FRotator(0,65,0),433,true);
    GardenBed(Center+FVector(1450,-284,5),{467,197},FRotator(0,-81,0),545,false);
    GardenBed(Center+FVector(1520,807,5),{333,235},FRotator(0,77,0),329,true);
}

void AOutdoorParkMode::BuildPendulumStation(FVector Center)
{
    const auto At = [&](double X,double Y,double Z) { return Center+FVector(X,Y,Z); };
    const FVector QueueRoof = At(-1490,654,324);
    Box(EColor::Steel,QueueRoof-FVector(0,0,14),{455,672,15});
    for (int32 Panel = 0; Panel < 6; ++Panel)
    {
        const double Y = 384 + Panel*108;
        Box(EColor::Teal,At(-1490,Y,327),{476,110,10});
        Beam(EColor::Steel,At(-1709,Y-51,306),At(-1271,Y-51,306),9);
    }
    for (double X : {-1691.0,-1289.0})
    {
        for (double Y : {354.0,948.0})
        {
            RoundedBox(EColor::Concrete,At(X,Y,22),{51,51,39});
            Box(EColor::Steel,At(X,Y,45),{28,28,9});
            Box(EColor::Teal,At(X,Y,173),{15,15,257});
            Beam(EColor::Steel,At(X,Y,253),At(X,FMath::Lerp(Y,654.0,.19),306),8);
        }
        Tube(EColor::Steel,At(X,342,319),At(X,967,319),7);
    }
    for (double Y : {490.0,824.0})
    {
        Box(EColor::IvoryLight,At(-1490,Y,300),{111,18,5});
        FixtureLight(At(-1490,Y,297),105,324);
    }
    for (double Side : {-1.0,1.0})
    {
        for (int32 Marker = 0; Marker < 7; ++Marker)
        {
            const double Y = 396+Marker*81;
            Box(EColor::Gold,At(-1490+Side*80,Y,17),{9,50,2});
        }
    }
    auto* Hardware = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/PendulumBoardingHardware"));
    UMaterialInterface* HardwareFinish = Hardware ? Hardware : Surface.Get();
    UMaterialInstanceDynamic* Paint = nullptr;
    if (HardwareFinish)
    {
        Paint = UMaterialInstanceDynamic::Create(HardwareFinish,this);
        Paint->SetVectorParameterValue(TEXT("Tint"),FLinearColor(FColor(214,164,78)));
        Paint->SetScalarParameterValue(TEXT("Roughness"),.72);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PendulumBoardingGates); ++Index)
    {
        const double Side = Index == 0 ? -1 : 1;
        const FVector Socket = At(-897,Side*144,18);
        RoundedBox(EColor::Concrete,Socket,{47,44,18});
        Tube(EColor::Steel,Socket+FVector(0,0,8),Socket+FVector(0,0,121),13);

        auto* Gate = NewObject<USceneComponent>(this);
        Gate->SetupAttachment(ParkRoot);
        Gate->SetRelativeLocation(Socket);
        Gate->RegisterComponent();
        PendulumBoardingGates[Index] = Gate;
        const auto Part = [&](FVector Location,FVector Scale)
        {
            if (auto* Mesh = PlaceSceneryProp(Gate,TEXT("/Engine/BasicShapes/Cube"),Location,0,1))
            {
                Mesh->SetRelativeScale3D(Scale);
                Mesh->SetCastShadow(false);
                if (Paint)
                {
                    Mesh->SetMaterial(0,Paint);
                }
            }
        };
        for (double Height : {31.0,99.0})
        {
            Part(FVector(0,-Side*66,Height),FVector(.065,1.34,.065));
        }
        for (double Y : {19.0,42.0,65.0,88.0,111.0,132.0})
        {
            Part(FVector(0,-Side*Y,65),FVector(.045,.045,.67));
        }
    }
    constexpr double Deck = OutdoorParkLayout::GiantPendulumDeckTop;
    RoundedBox(EColor::Concrete,At(-700,0,9),{342,275,18});
    for (int32 Tread = 0; Tread < 5; ++Tread)
    {
        const double X = -752+Tread*35;
        const double Top = FMath::Lerp(18.0,Deck,(Tread+1)/5.0);
        Box(EColor::Concrete,At(X,0,Top*.5),{35.6,219,Top});
        Box(EColor::FerrisFloor,At(X,0,Top+.7),{35,215,1.4});
        Box(EColor::Gold,At(X-15.2,0,Top+1.5),{4.8,211,1.3});
    }
    for (double Side : {-1.,1.})
    {
        const FVector RailFoot = At(-766,Side*111,24);
        const FVector RailHead = At(-595,Side*111,Deck);
        Tube(EColor::Steel,RailFoot+FVector(0,0,44),RailHead+FVector(0,0,44),4.4);
        Tube(EColor::Gold,RailFoot+FVector(0,0,87),RailHead+FVector(0,0,87),7.3);
        for (const FVector Foot : {RailFoot,FMath::Lerp(RailFoot,RailHead,.53),RailHead})
        {
            Disk(EColor::Steel,Foot,8.5,5.1);
            Tube(EColor::Steel,Foot,Foot+FVector(0,0,87),6.2);
        }
        RoundedBox(EColor::Steel,At(-634,Side*107,42),{34,24,35});
        Tube(EColor::Gold,At(-634,Side*95,52),At(-634,Side*119,52),11.2);
    }
    RoundedBox(EColor::Steel,At(-580,0,Deck-4),{36,219,11});
    auto* Steps = NewObject<USceneComponent>(this);
    Steps->SetupAttachment(ParkRoot);
    Steps->SetRelativeLocation(At(-580,0,Deck+1));
    Steps->RegisterComponent();
    PendulumBoardingSteps = Steps;
    UMaterialInstanceDynamic* TreadFinish = HardwareFinish
        ? UMaterialInstanceDynamic::Create(HardwareFinish,Steps) : nullptr;
    if (TreadFinish)
    {
        TreadFinish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.19f,.22f,.22f));
        TreadFinish->SetScalarParameterValue(TEXT("Roughness"),.74f);
    }
    const auto StepPart = [&](FVector Location,FVector Dimensions,UMaterialInterface* Finish)
    {
        if (auto* Part = PlaceSceneryProp(Steps,TEXT("/Engine/BasicShapes/Cube"),Location,0,1))
        {
            Part->SetRelativeScale3D(Dimensions/100.0);
            Part->SetCastShadow(false);
            if (Finish)
            {
                Part->SetMaterial(0,Finish);
            }
        }
    };
    UMaterialInstanceDynamic* GripFinish = Hardware
        ? UMaterialInstanceDynamic::Create(Hardware,Steps) : TreadFinish;
    if (GripFinish && GripFinish != TreadFinish)
    {
        GripFinish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.27f,.29f,.30f));
        GripFinish->SetScalarParameterValue(TEXT("Grip"),1);
    }
    for (int32 Tread = 0; Tread < 6; ++Tread)
    {
        const FVector Edge(Tread*26,0,Tread*21);
        StepPart(Edge-FVector(0,0,5),{28,191,10},TreadFinish);
        StepPart(Edge+FVector(0,0,.4),{24,187,1.1},GripFinish);
        StepPart(Edge-FVector(12,0,1),{4,189,3},Paint);
        if (Tread > 0)
        {
            for (double Side : {-1.,1.})
            {
                StepPart(Edge+FVector(-12,Side*90,-15),{5,8,21},TreadFinish);
            }
        }
    }
    StepPart({138,0,104},{20,191,8},TreadFinish);
    StepPart({138,0,108.5},{18,187,1.2},GripFinish);
    StepPart({147,0,108.8},{3,189,2.3},Paint);
    for (int32 Index = 0; Index < 2; ++Index)
    {
        const double Side = Index == 0 ? -1. : 1.;
        const FVector Start(1,Side*88,82);
        const FVector End(143,Side*88,190);
        const FVector Rail = End-Start;
        if (auto* Part = PlaceSceneryProp(Steps,TEXT("/Engine/BasicShapes/Cube"),(Start+End)*.5,0,1))
        {
            Part->SetRelativeRotation(Rail.Rotation());
            Part->SetRelativeScale3D(FVector(Rail.Size(),6.6,6.6)*.01);
            Part->SetCastShadow(false);
            if (Paint)
            {
                Part->SetMaterial(0,Paint);
            }
        }
        for (double T : {0.,.5,1.})
        {
            const FVector Post = FMath::Lerp(Start,End,T);
            StepPart(Post-FVector(0,0,41),{5.3,5.3,82},TreadFinish);
        }
        PendulumStepBarrels[Index] = PlaceSceneryProp(ParkRoot,TEXT("/Engine/BasicShapes/Cylinder"),FVector::ZeroVector,0,1);
        PendulumStepRods[Index] = PlaceSceneryProp(ParkRoot,TEXT("/Engine/BasicShapes/Cylinder"),FVector::ZeroVector,0,1);
        if (Paint && PendulumStepBarrels[Index])
        {
            PendulumStepBarrels[Index]->SetCastShadow(false);
            PendulumStepBarrels[Index]->SetMaterial(0,Paint);
        }
        if (TreadFinish && PendulumStepRods[Index])
        {
            PendulumStepRods[Index]->SetCastShadow(false);
            PendulumStepRods[Index]->SetMaterial(0,TreadFinish);
        }
    }
    Tube(EColor::Steel,At(-580,-112,109),At(-580,112,109),13);
    Tube(EColor::Steel,At(-762,325,11),At(-762,325,219),10);
    PendulumBoardingSign = Sign(At(-771,325,213),TEXT("可以登车"),FRotator(0,180,0),.87);
    PendulumBoardingSign->SetTextRenderColor(FColor(211,246,218));
    SetPendulumRestraintAngle(PendulumRestraintAngle);
}

void AOutdoorParkMode::BuildPendulumServiceAccess(FVector Center)
{
    // The maintenance decks sit outside the rotor and under the fixed drive housings.
    const auto At = [&](double X,double Y,double Z) { return Center+FVector(X,Y,Z); };
    for (double Side : {-1.0,1.0})
    {
        const double Inner = Side*673;
        const double Outer = Side*844;
        const double DeckX = (Inner+Outer)*.5;
        const double DeckZ = 2355;
        Box(EColor::Steel,At(DeckX,0,DeckZ),{171,391,18});
        for (double Y : {-189.0,189.0})
        {
            Beam(EColor::Steel,At(DeckX,Y,DeckZ-8),At(Side*570,Y,DeckZ-159),14);
            Beam(EColor::Gold,At(Inner,Y,DeckZ+107),At(Outer,Y,DeckZ+107),7);
            Beam(EColor::Gold,At(Inner,Y,DeckZ+57),At(Outer,Y,DeckZ+57),6);
        }
        for (double Y : {-189.0,0.0,189.0})
        {
            Beam(EColor::Gold,At(Outer,Y,DeckZ+9),At(Outer,Y,DeckZ+107),7);
        }
        for (double Height : {57.0,107.0})
        {
            Beam(EColor::Gold,At(Outer,-189,DeckZ+Height),At(Outer,189,DeckZ+Height),7);
        }
        for (int32 Slat = -5; Slat <= 5; ++Slat)
        {
            Box(EColor::Concrete,At(DeckX,Slat*32,DeckZ+10),{155,5,3});
        }
    }

    const FVector Foot = At(-747,1070,108);
    const FVector Landing = At(-747,181,2355);
    const FVector RailOffset(34,0,0);
    for (double Side : {-1.0,1.0})
    {
        Beam(EColor::Steel,Foot+Side*RailOffset,Landing+Side*RailOffset,9);
    }
    for (int32 Rung = 1; Rung <= 64; ++Rung)
    {
        const FVector Step = FMath::Lerp(Foot,Landing,Rung/65.0);
        Tube(EColor::Steel,Step-RailOffset,Step+RailOffset,4);
    }
    for (double Height : {.20,.41,.63,.84})
    {
        const FVector Bracket = FMath::Lerp(Foot,Landing,Height);
        Beam(EColor::Teal,Bracket,At(-564,FMath::Lerp(1030.0,0.0,Height*.91),Bracket.Z-Center.Z),12);
    }
    RoundedBox(EColor::Steel,At(-759,1092,183),{24,120,152});
    Box(EColor::Gold,At(-776,1092,208),{8,71,22});
}

void AOutdoorParkMode::SetPendulumRestraintAngle(double Angle)
{
    const bool bOpened = Angle >= 73;
    if (PendulumBoardingSign && bOpened != (PendulumRestraintAngle >= 73))
    {
        PendulumBoardingSign->SetText(FText::FromString(bOpened ? TEXT("可以登车") : TEXT("暂停登车")));
        PendulumBoardingSign->SetTextRenderColor(bOpened ? FColor(211,246,218) : FColor(255,206,131));
    }
    PendulumRestraintAngle = Angle;
    if (PendulumBoardingSteps)
    {
        const double Stow = 1-FMath::SmoothStep(0.0,74.0,Angle);
        PendulumBoardingSteps->SetRelativeRotation(FRotator(91*Stow,0,0));
        const FTransform Steps = PendulumBoardingSteps->GetRelativeTransform();
        const auto PositionLink = [](UStaticMeshComponent* Mesh,FVector From,FVector To,double Diameter)
        {
            if (Mesh)
            {
                const FVector Axis = To-From;
                Mesh->SetRelativeLocationAndRotation((From+To)*.5,FRotationMatrix::MakeFromZ(Axis).Rotator());
                Mesh->SetRelativeScale3D(FVector(Diameter,Diameter,Axis.Size())*.01);
            }
        };
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const double Side = Index == 0 ? -1. : 1.;
            const FVector Fixed = Steps.GetLocation()+FVector(-54,Side*107,-57);
            const FVector Moving = Steps.TransformPosition(FVector(70,Side*96,-10));
            const FVector Axis = (Moving-Fixed).GetSafeNormal();
            const FVector SleeveEnd = Fixed+Axis*53;
            PositionLink(PendulumStepBarrels[Index],Fixed,SleeveEnd,12);
            PositionLink(PendulumStepRods[Index],SleeveEnd-Axis*8,Moving,6.3);
        }
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(PendulumBoardingGates); ++Index)
    {
        if (auto* Gate = PendulumBoardingGates[Index].Get())
        {
            const double Side = Index == 0 ? -1 : 1;
            Gate->SetRelativeRotation(FRotator(0,Side*90*Angle/74,0));
        }
    }
}
