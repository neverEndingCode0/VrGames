#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Algo/BinarySearch.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
void SampleSpline(TConstArrayView<FVector> Markers, TArray<FVector>& Points, TArray<double>& Distances)
{
    Points.Reset();
    Distances.Reset();
    const auto Add = [&](FVector Point)
    {
        Distances.Add(Points.IsEmpty() ? 0 : Distances.Last() + FVector::Distance(Points.Last(), Point));
        Points.Add(Point);
    };
    for (int32 Index = 0; Index + 1 < Markers.Num(); ++Index)
    {
        const FVector From = Markers[Index], To = Markers[Index+1];
        const FVector Start = (To - Markers[FMath::Max(0,Index-1)]).GetSafeNormal();
        const FVector End = (Markers[FMath::Min(Markers.Num()-1,Index+2)] - From).GetSafeNormal();
        const double Span = FVector::Distance(From,To);
        const int32 Steps = FMath::Max(3,FMath::CeilToInt(Span / 62));
        for (int32 Section = 0; Section < Steps; ++Section)
        {
            Add(FMath::CubicInterp(From,Start*Span,To,End*Span,double(Section)/Steps));
        }
    }
    Add(Markers.Last());
}

struct FCanalSurface
{
    TArray<FVector> Vertices;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;

    void Edge(FVector A, FVector B, FVector Normal, double Station, bool bPrevious)
    {
        const int32 Index = Vertices.Num();
        Vertices.Append({A,B});
        Normals.Append({Normal,Normal});
        UVs.Append({{Station/100,0},{Station/100,FVector::Distance(A,B)/100}});
        if (bPrevious)
        {
            Triangles.Append({Index-2,Index-1,Index+1,Index-2,Index+1,Index});
        }
    }

    void Apply(UProceduralMeshComponent* Mesh, int32 Section, UMaterialInterface* Material) const
    {
        Mesh->CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, UVs, {}, {}, false);
        Mesh->SetMaterial(Section,Material);
    }
};
}

UMaterialInterface* AOutdoorParkMode::FlumeWaterFinish(float Flow, float Agitation, FVector Bedding, double Width)
{
    auto* Base = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/ParkWaterEffects/M_FlumeSurface.M_FlumeSurface"));
    if (!Base)
    {
        return WaterSurface.Get();
    }
    auto* Water = UMaterialInstanceDynamic::Create(Base,this);
    Water->SetScalarParameterValue(TEXT("Flow"),Flow);
    Water->SetScalarParameterValue(TEXT("WidthMeters"),Width/100);
    Water->SetScalarParameterValue(TEXT("Agitation"),Agitation);
    Water->SetVectorParameterValue(TEXT("Bedding"),FLinearColor(Bedding.X,Bedding.Y,Bedding.Z));
    return Water;
}

void AOutdoorParkMode::BuildFlumeWaterStrip(FVector From, FVector To, double Width, float Flow, float Agitation)
{
    const FVector Along = To-From;
    const FVector Cross = FVector::CrossProduct(FVector::UpVector,Along).GetSafeNormal();
    const FVector Bedding = FVector::CrossProduct(Along,Cross).GetSafeNormal();
    FCanalSurface Water;
    Water.Edge(From-Cross*Width*.5,From+Cross*Width*.5,Bedding,0,false);
    Water.Edge(To-Cross*Width*.5,To+Cross*Width*.5,Bedding,Along.Size(),true);
    auto* Mesh = NewObject<UProceduralMeshComponent>(this);
    Mesh->SetupAttachment(ParkRoot);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    Water.Apply(Mesh,0,FlumeWaterFinish(Flow,Agitation,Bedding,Width));
    Mesh->RegisterComponent();
}

void AOutdoorParkMode::BuildFlumeCourse(FVector Center)
{
    const auto W = [&](double X, double Y, double Z = 124) { return Center + FVector(X,Y,Z); };
    const FVector Dock = W(-1460,15);
    const FVector EnterLift = (FlumeLiftEnd - FlumeLiftStart).GetSafeNormal2D();
    const FVector Outbound[] = {
        Dock, W(-1460,440), W(-1450,1110), W(-1340,1890), W(-895,2610), W(-50,3180),
        W(1150,3470), W(2660,3400), W(3980,2940), W(4780,2140), W(5160,1030), W(5150,-530),
        W(4680,-1440), W(3760,-1510), W(2890,-1010), W(2690,-10), W(2370,1020), W(1620,1530),
        W(715,1760), W(-185,1470), W(-740,1090), W(-845,665), FlumeLiftStart - EnterLift*355,
        FlumeLiftStart
    };
    const FVector Homebound[] = {
        FlumeSplash, W(-1200,-245,135), W(-1400,-208,126), W(-1460,-84), Dock
    };
    SampleSpline(Outbound, FlumeCruise, FlumeCruiseDistances);
    SampleSpline(Homebound, FlumeReturn, FlumeReturnDistances);
    FlumeCruiseSeconds = FlumeCruiseDistances.Last()/527.0 + FlumeDepartureSeconds + FlumeAccelerationSeconds*.5;

    // Match the belt and descent tangents through the elevated U-turn.
    const FVector Belt = (FlumeLiftEnd-FlumeLiftStart).GetSafeNormal();
    const FVector Chute = (FlumeSplash-FlumeStart).GetSafeNormal();
    for (int32 Step = 0; Step <= 28; ++Step)
    {
        const FVector Point = FMath::CubicInterp(FlumeLiftEnd,
            FVector(Belt.X*1100,Belt.Y*1100,123), FlumeStart,
            FVector(Chute.X*1100,Chute.Y*1100,-133), Step/28.0);
        FlumeTurnDistances.Add(FlumeTurn.IsEmpty() ? 0 : FlumeTurnDistances.Last() + FVector::Distance(FlumeTurn.Last(),Point));
        FlumeTurn.Add(Point);
    }

    const auto BuildCanal = [&](const TArray<FVector>& Points, const TArray<double>& Distances, bool bCrest)
    {
        auto* Canal = NewObject<UProceduralMeshComponent>(this);
        Canal->SetupAttachment(ParkRoot);
        Canal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Canal->SetCastShadow(bCrest);
        FCanalSurface Water, LeftBank, RightBank, LeftCap, RightCap, LeftFace, RightFace, Underside;
        FCanalSurface LeftWetEdge, RightWetEdge;
        const double Width = bCrest ? 106 : 139;
        bool bPrevious = false;
        for (int32 Index = 0; Index < Points.Num(); ++Index)
        {
            const FVector Point = Points[Index];
            if (!bCrest && !bPrevious && Point.Y - Center.Y < 118)
            {
                continue;
            }
            const FVector Ahead = Points[FMath::Min(Index+1,Points.Num()-1)];
            const FVector Behind = Points[FMath::Max(0,Index-1)];
            const FVector Cross = FVector::CrossProduct(FVector::UpVector,(Ahead-Behind).GetSafeNormal2D());
            const FVector WaterLevel = Point - FVector(0,0,23.8);
            const FVector Rim = Point + FVector(0,0,13);
            const FVector Foot(Point.X,Point.Y,bCrest ? Point.Z-76 : 4);
            const double S = Distances[Index];
            Water.Edge(WaterLevel - Cross*Width,WaterLevel + Cross*Width,FVector::UpVector,S,bPrevious);
            LeftBank.Edge(Rim - Cross*Width,Foot - Cross*Width,Cross,S,bPrevious);
            RightBank.Edge(Foot + Cross*Width,Rim + Cross*Width,-Cross,S,bPrevious);
            const FVector WetLow = WaterLevel - FVector(0,0,1);
            const FVector WetHigh = WaterLevel + FVector(0,0,12);
            LeftWetEdge.Edge(WetHigh-Cross*(Width-.11),WetLow-Cross*(Width-.11),Cross,S,bPrevious);
            RightWetEdge.Edge(WetLow+Cross*(Width-.11),WetHigh+Cross*(Width-.11),-Cross,S,bPrevious);
            LeftCap.Edge(Rim - Cross*(Width+32),Rim - Cross*Width,FVector::UpVector,S,bPrevious);
            RightCap.Edge(Rim + Cross*Width,Rim + Cross*(Width+32),FVector::UpVector,S,bPrevious);
            LeftFace.Edge(Foot - Cross*(Width+32),Rim - Cross*(Width+32),-Cross,S,bPrevious);
            RightFace.Edge(Rim + Cross*(Width+32),Foot + Cross*(Width+32),Cross,S,bPrevious);
            if (bCrest)
            {
                Underside.Edge(Foot + Cross*(Width+32),Foot - Cross*(Width+32),
                    FVector::DownVector,S,bPrevious);
            }
            bPrevious = true;
        }
        Water.Apply(Canal,0,FlumeWaterFinish(bCrest ? 1.52f : .84f,bCrest ? .54f : .38f,FVector::UpVector,Width*2));
        LeftBank.Apply(Canal,1,ConcreteSurface);
        RightBank.Apply(Canal,2,ConcreteSurface);
        LeftCap.Apply(Canal,3,ConcreteSurface);
        RightCap.Apply(Canal,4,ConcreteSurface);
        LeftFace.Apply(Canal,5,ConcreteSurface);
        RightFace.Apply(Canal,6,ConcreteSurface);
        if (bCrest)
        {
            Underside.Apply(Canal,7,SteelSurface);
        }
        if (ConcreteSurface)
        {
            auto* WetStone = UMaterialInstanceDynamic::Create(ConcreteSurface,this);
            WetStone->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.45f,.51f,.46f));
            WetStone->SetScalarParameterValue(TEXT("Roughness"),.68);
            LeftWetEdge.Apply(Canal,8,WetStone);
            RightWetEdge.Apply(Canal,9,WetStone);
        }
        Canal->RegisterComponent();
    };
    BuildCanal(FlumeCruise, FlumeCruiseDistances, false);
    BuildCanal(FlumeTurn, FlumeTurnDistances, true);

    const FTransform Crown = SampleFlumeCourse(FlumeTurn,FlumeTurnDistances,.5);
    const FVector CrownAxis = Crown.GetRotation().GetForwardVector().GetSafeNormal2D();
    const FVector CrownAcross = FVector::CrossProduct(FVector::UpVector,CrownAxis);
    const FVector CrownBase(Crown.GetLocation().X,Crown.GetLocation().Y,24);
    const double Height = Crown.GetLocation().Z - CrownBase.Z - 74;
    for (double Side : {-1.0,1.0})
    {
        const FVector Foot = CrownBase + CrownAcross*170*Side;
        RoundedBox(EColor::Concrete,Foot,{108,113,48});
        Tube(EColor::Teal,Foot,Foot + FVector(0,0,Height),47);
        Tube(EColor::Steel,Foot + FVector(0,0,Height*.25),
            CrownBase - CrownAcross*170*Side + FVector(0,0,Height*.71),16);
    }
    Beam(EColor::Teal,CrownBase - CrownAcross*205 + FVector(0,0,Height),
        CrownBase + CrownAcross*205 + FVector(0,0,Height),43);

    const TCHAR* Rock = TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder");
    for (int32 Index = 2; Index < UE_ARRAY_COUNT(Outbound)-2; ++Index)
    {
        const FVector Here = Outbound[Index];
        const FVector Ahead = (Outbound[Index+1] - Outbound[Index-1]).GetSafeNormal2D();
        const FVector Cross = FVector::CrossProduct(FVector::UpVector,Ahead);
        const double Side = Index % 3 == 0 ? -1 : 1;
        const FVector Bank = FVector(Here.X,Here.Y,7) + Cross*Side*317;
        GardenBed(Bank, {232.0+Index%4*73,117.0+Index%3*22},
            Ahead.Rotation(), 2721+Index*29, Index%4 == 0);
        PlaceSceneryProp(ParkRoot,Rock,Bank - Cross*Side*111 + Ahead*103, Index*67,
            .63f + (Index%5)*.27f);
        if (Index % 4 == 1)
        {
            const FVector Other = FVector(Here.X,Here.Y,5) - Cross*Side*405;
            Tree(Other, .91+Index%3*.24, false);
            Shrub(Other + Ahead*123, 135);
        }
    }

    BuildFlumeCruiseBanks(Center);

    // Keep the underside clear for the boat while tying the deck into the bank.
    const FVector Bridge = W(5182,320,338);
    const FRotator DeckHeading(0,-3,0);
    const auto AtBridge = [&](double X, double Y, double Z)
    {
        return Bridge + DeckHeading.RotateVector(FVector(X,Y,Z));
    };
    Box(EColor::Steel, Bridge-FVector(0,0,16), {724,163,19}, DeckHeading);
    for (int32 Board = 0; Board < 30; ++Board)
    {
        RoundedBox(EColor::Wood,AtBridge(-348+24*Board,0,1),{23.15,174,13},DeckHeading);
    }
    for (double Side : {-1.0,1.0})
    {
        const double RailY = Side*77;
        Fence(AtBridge(-325,RailY,8),AtBridge(325,RailY,8),95);
        Box(EColor::Teal,AtBridge(0,RailY,-15),{726,15,39},DeckHeading);
        for (double X : {-302.0,-257.0,257.0,302.0})
        {
            Tube(EColor::Steel,AtBridge(X,RailY-Side*9,-17),AtBridge(X,RailY+Side*10,-17),5);
        }
        RoundedBox(EColor::Concrete,AtBridge(Side*302,0,-320),{178,228,33},DeckHeading);
        RoundedBox(EColor::Concrete,AtBridge(Side*302,0,-158),{112,163,302},DeckHeading);
        RoundedBox(EColor::Steel,AtBridge(Side*302,0,-28),{142,180,21},DeckHeading);
    }
}

void AOutdoorParkMode::BuildFlumeCruiseBanks(FVector Center)
{
    constexpr double Start = 7240;
    constexpr double End = 13030;
    constexpr int32 Steps = 45;
    const TCHAR* Rock = TEXT("/Game/RealScenery/FlumeBoulder/Boulder/StaticMeshes/Boulder");
    const TCHAR* Ledge = TEXT("/Game/RealScenery/FlumeRock/rock_face_02/StaticMeshes/rock_face_02");
    for (const double Side : {-1.0,1.0})
    {
        TArray<FVector> Vertices;
        TArray<FVector2D> UVs;
        TArray<int32> Faces;
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            const double Distance = FMath::Lerp(Start,End,double(Step)/Steps);
            const FTransform Frame = SampleFlumeCourse(FlumeCruise,FlumeCruiseDistances,
                Distance/FlumeCruiseDistances.Last());
            FVector Axis = Frame.GetLocation();
            const FVector Forward = Frame.GetRotation().GetForwardVector().GetSafeNormal2D();
            const FVector Across = FVector::CrossProduct(FVector::UpVector,Forward)*Side;
            Axis.Z = Center.Z;
            const double EdgeBlend = FMath::SmoothStep(Start,Start+780,Distance)
                * (1-FMath::SmoothStep(End-800,End,Distance));
            const double BridgeBlend = FMath::SmoothStep(180.0,480.0,FMath::Abs(Axis.Y-Center.Y-320));
            const double Shape = FMath::Sin(Distance*.0051+Side)*25 + FMath::Sin(Distance*.013)*12;
            const double Ridge = (112+Shape)*EdgeBlend*BridgeBlend;
            const double Shoulder = 313+48*FMath::Sin(Distance*.004+Side);
            const double Toe = 535+68*FMath::Sin(Distance*.0037-Side);
            const FVector Profile[] = {
                Axis+Across*168+FVector(0,0,9),
                Axis+Across*Shoulder+FVector(0,0,8+Ridge),
                Axis+Across*Toe+FVector(0,0,3)
            };
            for (const FVector& Vertex : Profile)
            {
                Vertices.Add(Vertex);
                UVs.Add(FVector2D(Vertex.X,Vertex.Y)/100);
            }
            if (Step != 0)
            {
                for (int32 Edge = 0; Edge < 2; ++Edge)
                {
                    const int32 A = (Step-1)*3+Edge;
                    if (Side > 0)
                    {
                        Faces.Append({A,A+1,A+4,A,A+4,A+3});
                    }
                    else
                    {
                        Faces.Append({A,A+4,A+1,A,A+3,A+4});
                    }
                }
            }

            if (Step % 3 == 2)
            {
                const FVector Coping = Axis+Across*155+FVector(0,0,137.5);
                Box(EColor::Steel,Coping,{2.4,30,1.6},Forward.Rotation());
            }
            if (Step % 3 != 1 || EdgeBlend < .55 || BridgeBlend < .6)
            {
                continue;
            }
            const int32 Plant = Step / 3;
            PlaceSceneryProp(ParkRoot,Rock,Profile[0]+Across*(88+Plant%3*21)+FVector(0,0,Ridge*.33),
                Forward.Rotation().Yaw+Plant*51, .55f+(Plant%5)*.21f);
            Shrub(Profile[1]+Forward*39,73+(Plant%5)*19);
            Shrub(Profile[1]+Across*78-Forward*53,62+(Plant%3)*22);
            if (Plant % 4 == 1)
            {
                const FVector Distant = Profile[2]+Across*104-Forward*82;
                FanPalm(Distant,.61+Plant%3*.15,Plant*47);
            }
            if ((Side < 0 && Plant == 4) || (Side > 0 && Plant == 7))
            {
                PlaceSceneryProp(ParkRoot,Ledge,Profile[1]+Across*83-FVector(0,0,124),
                    Forward.Rotation().Yaw-37*Side,.91f);
                PlaceSceneryProp(ParkRoot,Rock,Profile[1]+Across*107+Forward*103-FVector(0,0,38),
                    Forward.Rotation().Yaw+109,1.19f);
                PlaceSceneryProp(ParkRoot,Rock,Profile[1]+Across*164-Forward*58-FVector(0,0,49),
                    Forward.Rotation().Yaw-71,.82f);
            }
        }

        TArray<FVector> Normals;
        TArray<FProcMeshTangent> Tangents;
        UKismetProceduralMeshLibrary::CalculateTangentsForMesh(Vertices,Faces,UVs,Normals,Tangents);
        auto* Bank = NewObject<UProceduralMeshComponent>(this);
        Bank->SetupAttachment(ParkRoot);
        Bank->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Bank->SetCanEverAffectNavigation(false);
        Bank->SetCastShadow(false);
        Bank->CreateMeshSection_LinearColor(0,Vertices,Faces,Normals,UVs,{},Tangents,false);
        if (MeadowSurface || TurfSurface)
        {
            auto* Finish = UMaterialInstanceDynamic::Create(MeadowSurface ? MeadowSurface : TurfSurface,Bank);
            Finish->SetVectorParameterValue(TEXT("Tint"),FLinearColor(.81f,.94f,.88f));
            Bank->SetMaterial(0,Finish);
        }
        Bank->RegisterComponent();
    }
}

FTransform AOutdoorParkMode::SampleFlumeCourse(const TArray<FVector>& Course,
    const TArray<double>& Distances, double Alpha) const
{
    const double Distance = FMath::Clamp(Alpha,0.0,1.0) * Distances.Last();
    const int32 Next = FMath::Clamp(Algo::UpperBound(Distances,Distance),1,Course.Num()-1);
    const double Fraction = (Distance-Distances[Next-1]) / (Distances[Next]-Distances[Next-1]);
    const FVector From = Course[FMath::Max(0,Next-2)];
    const FVector To = Course[FMath::Min(Next+1,Course.Num()-1)];
    return FTransform((To-From).Rotation(),FMath::Lerp(Course[Next-1],Course[Next],Fraction));
}

double AOutdoorParkMode::FlumeCruiseProgress(double Seconds) const
{
    const double Moving = FMath::Max(0.,Seconds-FlumeDepartureSeconds);
    const double Effective = Moving < FlumeAccelerationSeconds
        ? FMath::Square(Moving)/(2*FlumeAccelerationSeconds) : Moving-FlumeAccelerationSeconds*.5;
    return FMath::Clamp(Effective/(FlumeCruiseSeconds-FlumeDepartureSeconds-FlumeAccelerationSeconds*.5),0.,1.);
}

void AOutdoorParkMode::ResetFlumeBoat()
{
    FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeCruise,FlumeCruiseDistances,0));
}
