#include "OutdoorParkMode.h"
#include "OutdoorParkLayout.h"

#include "Algo/BinarySearch.h"
#include "Camera/CameraActor.h"
#include "Components/TextRenderComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
constexpr int32 StartSection = OutdoorParkLayout::ParadeTheatreSection-7;
constexpr double FloatLength = 680;
constexpr double FloatWidth = 296;
constexpr double VehicleGap = 1540;
constexpr double CruiseSpeed = 300;

bool InVehicle(const FTransform& Pose, FVector Point, double Margin)
{
    const FVector Local = Pose.InverseTransformPosition(Point);
    return FMath::Abs(Local.X) < FloatLength*.5+Margin
        && FMath::Abs(Local.Y) < FloatWidth*.5+Margin;
}
struct FCoachSection
{
    double X;
    double Z;
    double HalfLength;
    double HalfWidth;
    double Radius;
};

void AddCoachShell(AActor* Owner, USceneComponent* Root, UMaterialInterface* Finish,
    FLinearColor Color, TConstArrayView<FCoachSection> Sections)
{
    constexpr int32 ArcSegments = 7;
    constexpr int32 RingSize = 4*(ArcSegments+1);
    TArray<FVector> Vertices;
    TArray<FVector> Normals;
    TArray<FVector2D> UVs;
    TArray<int32> Triangles;
    for (int32 Ring = 0; Ring < Sections.Num(); ++Ring)
    {
        const FCoachSection& Ref = Sections[Ring];
        const FCoachSection& Below = Sections[FMath::Max(0,Ring-1)];
        const FCoachSection& Above = Sections[FMath::Min(Ring+1,Sections.Num()-1)];
        const double Height = FMath::Max(1.0,Above.Z-Below.Z);
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            const double SideX = Corner == 0 || Corner == 3 ? 1 : -1;
            const double SideY = Corner < 2 ? 1 : -1;
            for (int32 Step = 0; Step <= ArcSegments; ++Step)
            {
                const double Angle = (Corner+double(Step)/ArcSegments)*UE_DOUBLE_PI*.5;
                const FVector Ray(FMath::Cos(Angle),FMath::Sin(Angle),0);
                FVector Vertex(Ref.X+(Ref.HalfLength-Ref.Radius)*SideX,
                    (Ref.HalfWidth-Ref.Radius)*SideY,Ref.Z);
                Vertex += Ray*Ref.Radius;
                Vertices.Add(Vertex);
                const double Growth = (Above.X-Below.X)*Ray.X + FMath::Abs(Ray.X)*(Above.HalfLength-Below.HalfLength)
                    + FMath::Abs(Ray.Y)*(Above.HalfWidth-Below.HalfWidth);
                Normals.Add(FVector(Ray.X,Ray.Y,-Growth/Height).GetSafeNormal());
                UVs.Add({Vertex.X/100+Vertex.Y/230,Vertex.Z/100});
            }
        }
        if (Ring > 0)
        {
            for (int32 Edge = 0; Edge < RingSize; ++Edge)
            {
                const int32 A = (Ring-1)*RingSize+Edge;
                const int32 B = (Ring-1)*RingSize+(Edge+1)%RingSize;
                Triangles.Append({A,A+RingSize,B+RingSize,A,B+RingSize,B});
            }
        }
    }
    const int32 Top = Vertices.Num();
    const FCoachSection& Cap = Sections.Last();
    Vertices.Add({Cap.X,0,Cap.Z});
    Normals.Add(FVector::UpVector);
    UVs.Add({Cap.X/100,0});
    for (int32 Edge = 0; Edge < RingSize; ++Edge)
    {
        const FVector Rim = Vertices[Top-RingSize+Edge];
        Vertices.Add(Rim);
        Normals.Add(FVector::UpVector);
        UVs.Add({Rim.X/100,Rim.Y/100});
        Triangles.Append({Top,Top+1+(Edge+1)%RingSize,Top+1+Edge});
    }

    auto* Shell = NewObject<UProceduralMeshComponent>(Owner);
    Shell->SetupAttachment(Root);
    Shell->SetMobility(EComponentMobility::Movable);
    Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shell->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UVs,{},{},false);
    if (Finish)
    {
        auto* Paint = UMaterialInstanceDynamic::Create(Finish,Shell);
        Paint->SetVectorParameterValue(TEXT("Tint"),Color);
        Shell->SetMaterial(0,Paint);
    }
    Shell->RegisterComponent();
}

}

void AOutdoorParkMode::BuildParadeFloats()
{
    using namespace OutdoorParkLayout;
    ParadeRouteDistances.Reserve(ParadeSections+1);
    ParadeRouteDistances.Add(0);
    for (int32 Section = 1; Section <= ParadeSections; ++Section)
    {
        ParadeRouteDistances.Add(ParadeRouteDistances.Last()
            + FVector::Dist2D(ParadePoint(Section-1),ParadePoint(Section)));
    }
    const FVector Plaza = ParadePoint(ParadeTheatreSection);
    const FVector Along = (ParadePoint(ParadeTheatreSection+1)-ParadePoint(ParadeTheatreSection-1)).GetSafeNormal2D();
    const FVector Out = FVector::CrossProduct(Along,FVector::UpVector);
    const FVector Switch = Plaza+Out*919-Along*510;
    RoundedBox(EColor::Concrete,Switch+FVector(0,0,54),{68,65,96},Out.Rotation());
    ParadeFloatLabel = Sign(Switch+FVector(0,0,153),TEXT("开启巡游"),(-Out).Rotation(),.68);
    for (double Side : {-1.0,1.0})
    {
        const FVector RailStart = Plaza+Out*472+Along*(Side*340)+FVector(0,0,24);
        const FVector RailEnd = Plaza+Out*472+Along*(Side*1970)+FVector(0,0,24);
        Fence(RailStart,RailEnd,89);
        Tube(EColor::Wood,RailStart+FVector(0,0,83),RailEnd+FVector(0,0,83),7);
        for (int32 Flag = 0; Flag < 4; ++Flag)
        {
            const FVector Pole = Plaza+Out*1030+Along*(Side*(790+Flag*339));
            Tube(EColor::Steel,Pole+FVector(0,0,24),Pole+FVector(0,0,241),6);
            Tube(EColor::Gold,Pole+FVector(0,0,246),Pole+FVector(0,0,257),8);
            RoundedBox(Flag%2 == 0 ? EColor::Coral : EColor::Teal,
                Pole+Along*(Side*28)+FVector(0,0,195),{12,67,83},Out.Rotation());
        }
    }

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ParadeFloatRoots); ++Index)
    {
        auto* Root = NewObject<USceneComponent>(this);
        Root->SetupAttachment(ParkRoot);
        Root->SetMobility(EComponentMobility::Movable);
        Root->RegisterComponent();
        ParadeFloatRoots[Index] = Root;
        BuildingParadeFloat = Index;

        const EColor Paint = Index == 0 ? EColor::Teal : EColor::Coral;
        RoundedBox(EColor::Steel,FVector(0,0,67),{FloatLength-28,262,37});
        const FLinearColor BodyTint(Index == 0 ? FColor(43,122,118) : FColor(185,66,47));
        const FCoachSection Body[] = {
            {0,83,305,118,47}, {0,99,333,142,56}, {0,139,340,149,62},
            {-1,161,330,145,59}, {-4,169,314,135,51}
        };
        AddCoachShell(this,Root,Surface,BodyTint,Body);
        RoundedBox(EColor::Cream,FVector(-20,0,171),{608,272,13});
        Box(EColor::Wood,FVector(-30,0,182),{594,260,9});
        for (double Side : {-1.0,1.0})
        {
            for (double X : {-215.0,215.0})
            {
                const FVector Tire(X,Side*123,49);
                Tube(EColor::Steel,Tire-FVector(0,21,0),Tire+FVector(0,21,0),47);
                Tube(EColor::Gold,Tire+FVector(0,Side*22,0),Tire+FVector(0,Side*25,0),25);
            }
            Tube(EColor::Gold,FVector(-306,Side*147,141),FVector(304,Side*147,141),5);
            for (int32 Lamp = -4; Lamp <= 4; ++Lamp)
            {
                Form(EForm::Sphere,EColor::IvoryLight,FVector(Lamp*63,Side*148,154),{14,13,14});
            }
            Form(EForm::Sphere,EColor::IvoryLight,FVector(334,Side*77,132),{17,37,34});
            auto* Wash = NewObject<UPointLightComponent>(this);
            Wash->SetupAttachment(Root);
            Wash->SetRelativeLocation({28,Side*105,52});
            Wash->SetMobility(EComponentMobility::Movable);
            Wash->SetIntensityUnits(ELightUnits::Lumens);
            Wash->SetIntensity(0);
            Wash->SetAttenuationRadius(262);
            Wash->SetLightColor(Index == 0 ? FLinearColor(.29,.78,1) : FLinearColor(1,.42,.19));
            Wash->SetCastShadows(false);
            Wash->RegisterComponent();
            ParadeFloatLights.Add(Wash);
        }
        const FCoachSection CabShell[] = {
            {223,178,103,99,28}, {221,208,100,98,27}, {213,252,83,94,26},
            {202,285,70,87,24}, {196,299,63,81,22}
        };
        AddCoachShell(this,Root,Surface,BodyTint,CabShell);
        RoundedBox(Paint,FVector(283,0,211),{93,182,53});
        RoundedBox(EColor::Steel,FVector(197,0,299),{126,163,12});
        const FRotator Windshield(-24,0,0);
        RoundedBox(EColor::Cream,FVector(289,0,262),{9,146,52},Windshield);
        RoundedBox(EColor::Glazing,FVector(295,0,262),{7,132,44},Windshield);
        for (double Side : {-1.0,1.0})
        {
            RoundedBox(EColor::Cream,FVector(207,Side*93,261),{103,7,59});
            RoundedBox(EColor::Glazing,FVector(207,Side*98,261),{91,5,49});
            Box(EColor::Gold,FVector(200,Side*100,226),{24,5,6});
        }
        Box(EColor::Gold,FVector(341,0,116),{13,133,43});
        for (int32 Vent = -3; Vent <= 3; ++Vent)
        {
            Box(EColor::Steel,FVector(348,Vent*17,116),{4,4,35});
        }

        if (Index == 0)
        {
            Disk(EColor::Steel,FVector(-56,0,192),112,19);
            Disk(EColor::Gold,FVector(-56,0,231),83,63);
            Tube(EColor::Steel,FVector(-56,0,245),FVector(-56,0,411),25);
            const FVector Planet(-56,0,438);
            Form(EForm::Sphere,EColor::Blue,Planet,{212,212,212});
            const FVector Inclined = FVector(.24,1,.37).GetSafeNormal();
            Hoop(EColor::Gold,Planet,FVector(1,0,0),Inclined,170,11,30);
            Hoop(EColor::Cream,Planet,FVector(1,0,0),Inclined,188,5,30);
            Hoop(EColor::Gold,Planet,FVector(1,0,0),FVector::UpVector,178,7,28);
            for (int32 Moon = 0; Moon < 6; ++Moon)
            {
                const double Angle = Moon*UE_DOUBLE_TWO_PI/6+.10;
                const FVector Arm = FVector(FMath::Cos(Angle),0,FMath::Sin(Angle));
                const FVector Rock = Planet+Arm*(215+(Moon%2)*27);
                Tube(EColor::Gold,Planet+Arm*177,Rock,4.5);
                Form(EForm::Sphere,Moon%2 == 0 ? EColor::Coral : EColor::IvoryLight,Rock,{37,37,37});
            }
        }
        else
        {
            // Two offset wheels sit above a model timber village.
            for (double Side : {-1.0,1.0})
            {
                const FVector Hub(-93+Side*99,Side*50,Side < 0 ? 427 : 361);
                RoundedBox(EColor::Wood,Hub-FVector(0,0,139),{99,109,191});
                RoundedBox(EColor::Cream,Hub-FVector(0,0,55),{118,122,21});
                Tube(EColor::Steel,Hub-FVector(0,56,0),Hub+FVector(0,56,0),22);
                Hoop(EColor::Gold,Hub,FVector(1,0,0),FVector::UpVector,132,8,26);
                Disk(EColor::Gold,Hub-FVector(0,0,30),14,57);
                for (int32 Blade = 0; Blade < 8; ++Blade)
                {
                    const double Angle = UE_DOUBLE_TWO_PI*Blade/8;
                    const FVector AlongBlade(FMath::Cos(Angle),0,FMath::Sin(Angle));
                    Tube(EColor::Wood,Hub,Hub+AlongBlade*124,5);
                    RoundedBox(Blade%2 == 0 ? EColor::Gold : EColor::Teal,Hub+AlongBlade*86,
                        {67,35,25},AlongBlade.Rotation());
                    Form(EForm::Sphere,EColor::IvoryLight,Hub+AlongBlade*131,{21,21,21});
                }
            }
            for (double Side : {-1.0,1.0})
            {
                const FVector Cabin(-240,Side*78,221);
                RoundedBox(EColor::Teal,Cabin,{78,66,71});
                Form(EForm::Cone,EColor::Gold,Cabin+FVector(0,0,58),{92,82,72});
                Box(EColor::IvoryLight,Cabin+FVector(-40,0,10),{5,31,25});
            }
        }
        Root->SetVisibility(false,true);
        BuildingParadeFloat = INDEX_NONE;
    }
}

FTransform AOutdoorParkMode::ParadeFloatPose(double Distance) const
{
    using namespace OutdoorParkLayout;
    const double Station = FMath::Fmod(ParadeRouteDistances[StartSection]+Distance,ParadeRouteDistances.Last());
    const int32 Next = FMath::Clamp(Algo::UpperBound(ParadeRouteDistances,Station),1,ParadeSections);
    const FVector A = ParadePoint(Next-1);
    const FVector B = ParadePoint(Next);
    const double Alpha = (Station-ParadeRouteDistances[Next-1])/(ParadeRouteDistances[Next]-ParadeRouteDistances[Next-1]);
    const FVector Before = (B-ParadePoint(Next-2+ParadeSections)).GetSafeNormal2D();
    const FVector After = (ParadePoint(Next+1)-A).GetSafeNormal2D();
    const FVector Point = FMath::Lerp(A,B,Alpha)+FVector(0,0,18);
    return FTransform(FMath::Lerp(Before,After,Alpha).Rotation(),Point);
}

void AOutdoorParkMode::StartParadeFloats()
{
    if (ParadeFloatProgress >= 0)
    {
        return;
    }
    ParadeFloatProgress = 0;
    ParadeFloatLabel->SetText(FText::FromString(TEXT("转身观演")));
    UpdateParadeFloats(0);
}

void AOutdoorParkMode::UpdateParadeFloats(float DeltaSeconds)
{
    if (ParadeFloatProgress < 0)
    {
        return;
    }
    const double Length = ParadeRouteDistances.Last();
    const double Proposed = ParadeFloatProgress+CruiseSpeed*DeltaSeconds;
    FVector Visitor = ViewCamera->GetActorLocation();
    if (bWasXR)
    {
        FRotator Heading;
        GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(Visitor,Heading);
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ParadeFloatRoots); ++Index)
    {
        const double Distance = Proposed-Index*VehicleGap;
        if (SelectedView == 0 && Visitor.Z < 390 && Distance >= 0 && Distance < Length
            && InVehicle(ParadeFloatPose(Distance),Visitor,68))
        {
            return;
        }
    }

    const double StageMarker = ParadeRouteDistances[OutdoorParkLayout::ParadeTheatreSection]-ParadeRouteDistances[StartSection];
    if (ParadeFloatProgress < StageMarker && Proposed >= StageMarker
        && FVector::DistSquared2D(Visitor,ParadeFloatPose(StageMarker).GetLocation()) < FMath::Square(3800.0))
    {
        if (auto* Bell = LoadObject<USoundBase>(nullptr,TEXT("/Game/Audio/Bell.Bell")))
        {
            UGameplayStatics::PlaySoundAtLocation(this,Bell,ParadeFloatPose(StageMarker).GetLocation(),.85);
        }
    }
    ParadeFloatProgress = Proposed;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(ParadeFloatRoots); ++Index)
    {
        const double Distance = ParadeFloatProgress-Index*VehicleGap;
        const bool bOnRoute = Distance >= 0 && Distance < Length;
        USceneComponent* Root = ParadeFloatRoots[Index];
        if (bOnRoute)
        {
            Root->SetRelativeTransform(ParadeFloatPose(Distance));
        }
        if (Root->IsVisible() != bOnRoute)
        {
            Root->SetVisibility(bOnRoute,true);
        }
    }
    if (ParadeFloatProgress >= Length+VehicleGap)
    {
        ParadeFloatProgress = -1;
        ParadeFloatLabel->SetText(FText::FromString(TEXT("开启巡游")));
    }
}

void AOutdoorParkMode::UpdateParadeLighting(float DeltaSeconds)
{
    const double Target = ParadeFloatProgress >= 0 ? 1 : 0;
    const double Next = FMath::FInterpConstantTo(ParadeDusk,Target,double(DeltaSeconds),.24);
    if (Next == ParadeDusk)
    {
        return;
    }
    ParadeDusk = Next;
    const float Blend = FMath::SmoothStep(0.0,1.0,ParadeDusk);
    if (ParkSun)
    {
        ParkSun->SetIntensity(FMath::Lerp(2.95f,.96f,Blend));
        ParkSun->SetRelativeRotation(FRotator(FMath::Lerp(-38.f,-16.f,Blend),34,0));
        ParkSun->SetLightColor(FLinearColor::LerpUsingHSV(
            FLinearColor(FColor(255,246,231)),FLinearColor(1.f,.67f,.46f),Blend));
    }
    if (ParkAmbient)
    {
        ParkAmbient->SetIntensity(FMath::Lerp(.88f,.70f,Blend));
        ParkAmbient->SetLightColor(FLinearColor::LerpUsingHSV(
            FLinearColor::White,FLinearColor(.66f,.77f,1.f),Blend));
    }
    if (ParkHaze)
    {
        ParkHaze->SetFogInscatteringColor(FMath::Lerp(
            FLinearColor(.63f,.52f,.43f),FLinearColor(.31f,.39f,.57f),Blend));
    }
    if (ParadeSky)
    {
        ParadeSky->SetScalarParameterValue(TEXT("ParadeDusk"),Blend);
    }
    for (UPointLightComponent* Lamp : ParadeApronLights)
    {
        Lamp->SetIntensity(FMath::Lerp(255.f,1080.f,Blend));
    }
    for (UPointLightComponent* Lamp : ParadeFloatLights)
    {
        Lamp->SetIntensity(63.f*Blend);
    }
}

bool AOutdoorParkMode::BlocksParadeWalking(FVector Previous, FVector Requested) const
{
    if (ParadeFloatProgress < 0)
    {
        return false;
    }
    for (const USceneComponent* Root : ParadeFloatRoots)
    {
        if (Root && Root->IsVisible() && InVehicle(Root->GetRelativeTransform(),Requested,29)
            && !InVehicle(Root->GetRelativeTransform(),Previous,29))
        {
            return true;
        }
    }
    return false;
}
