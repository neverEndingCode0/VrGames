#include "OutdoorParkMode.h"
#include "SceneryProp.h"

#include "Algo/BinarySearch.h"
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
    FlumeCruiseSeconds = FlumeCruiseDistances.Last()/527.0;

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
        UMaterialInterface* Lagoon = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/Materials/ParkWaterEffects/LagoonWater.LagoonWater"));
        Water.Apply(Canal,0,Lagoon ? Lagoon : WaterSurface.Get());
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

    // A service bridge spans the canal with a clear opening beneath the deck.
    const FVector Bridge = W(5182,320,338);
    Box(EColor::Wood, Bridge, {724,167,31}, FRotator(0,-3,0));
    for (double Side : {-1.0,1.0})
    {
        const FVector A = Bridge + FVector(-325,Side*72,17);
        Fence(A,A + FVector(650,0,0),88);
        const FVector Pedestal = Bridge + FVector(Side*298,0,-159);
        RoundedBox(EColor::Concrete,Pedestal,{98,185,334});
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

void AOutdoorParkMode::ResetFlumeBoat()
{
    FlumeBoat->SetRelativeTransform(SampleFlumeCourse(FlumeCruise,FlumeCruiseDistances,0));
}
