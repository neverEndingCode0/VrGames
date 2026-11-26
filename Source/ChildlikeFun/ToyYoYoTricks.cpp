#include "ToyScene.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
struct FThrow
{
    FVector WindUp;
    FVector Release;
    float FlickSeconds;
};

const FThrow Throws[] = {
    {{0, 0, 24}, {0, 0, -19}, 0.23f},
    {{-13, 0, 21}, {15, 0, -23}, 0.22f},
    {{0, -18, 18}, {0, 14, -22}, 0.22f},
    {{0, 18, 19}, {0, -14, -23}, 0.23f},
    {{7, 0, 18}, {-16, 0, -24}, 0.21f},
    {{-6, -7, 31}, {9, 10, -20}, 0.16f},
};

const FVector Swings[][4] = {
    {{0, -21, 0}, {0, 23, 0}, {0, 10, -3}, {0, 0, 0}},
    {{-23, 0, -2}, {20, 0, 0}, {8, 0, -3}, {0, 0, 0}},
    {{0, -17, -16}, {0, 0, 4}, {0, 19, -15}, {0, 0, 0}},
    {{-15, -15, -5}, {18, -13, -5}, {16, 15, -5}, {-12, 16, -5}},
    {{-17, -14, -4}, {16, 12, 2}, {-18, 12, -4}, {17, -14, 2}},
    {{0, -22, -3}, {0, 23, -3}, {0, -17, -7}, {0, 18, -7}},
};

const FVector Rolls[][2] = {
    {{-24, 0, 0}, {18, 0, 0}},
    {{-16, -21, 0}, {9, -28, 0}},
    {{-15, 21, 0}, {8, 28, 0}},
    {{-18, -12, 0}, {16, 16, 0}},
    {{-16, 13, 0}, {15, -17, 0}},
    {{-29, 0, 0}, {20, 0, 0}},
};

const FVector Returns[] = {
    {0, 0, 28}, {4, -14, 32}, {3, 14, 32}, {-12, 0, 31}, {13, 0, 31}, {0, 0, 40},
};

const FColor TrailHues[] = {FColor(102, 224, 216), FColor(157, 150, 251),
    FColor(249, 188, 87), FColor(246, 129, 168)};
}

const TCHAR* UChildlikeToyScene::YoYoTrickName(int32 Index)
{
    static const TCHAR* Names[] = {
        TEXT("直线甩"), TEXT("前推甩"), TEXT("左摆甩"), TEXT("右摆甩"), TEXT("回腕甩"), TEXT("高位快甩"),
        TEXT("左右钟摆"), TEXT("前后钟摆"), TEXT("横向弧摆"), TEXT("环形摆"), TEXT("交叉摆"), TEXT("双回摆"),
        TEXT("直线遛狗"), TEXT("向左滚"), TEXT("向右滚"), TEXT("斜线滚"), TEXT("反斜线滚"), TEXT("长距离滚"),
        TEXT("直提收球"), TEXT("偏左收球"), TEXT("偏右收球"), TEXT("后拉收球"), TEXT("前迎收球"), TEXT("高位收球"),
    };
    check(Index >= 0 && Index < UE_ARRAY_COUNT(Names));
    return Names[Index];
}

const TCHAR* UChildlikeToyScene::YoYoTrickCategory(int32 Page)
{
    static const TCHAR* Categories[] = {TEXT("甩球"), TEXT("空中摆动"), TEXT("触地滚动"), TEXT("回收")};
    return Categories[Page];
}

bool UChildlikeToyScene::CanStartYoYoTrick(int32 Index) const
{
    return Index >= 0 && Index < YoYoTricksPerPage * YoYoTrickPages && !IsYoYoTrickPlaying()
        && (IsYoYoInHand() || (Index >= YoYoTricksPerPage && CanTugYoYo()));
}

bool UChildlikeToyScene::StartYoYoTrick(int32 Index)
{
    if (!CanStartYoYoTrick(Index))
    {
        return false;
    }
    const int32 Page = Index / YoYoTricksPerPage;
    const int32 Variant = Index % YoYoTricksPerPage;
    const FQuat Wrist = YoYoWrist;
    const FVector Axle = Wrist.GetRightVector();
    FVector Origin = YoYoAnchor;
    Origin.X = FMath::Min(Origin.X, TabletopPlacement(0).X - 65.0);
    Origin.Z = FMath::Clamp(Origin.Z, 145.0, 163.0);
    FVector Last = YoYoAnchor;
    const auto Cue = [&](FVector At, float Seconds, float Roll = 0.0f, bool bThrow = false)
    {
        YoYoCues.Add({FTransform(FQuat(Axle, Roll) * Wrist, At), Seconds, bThrow});
        Last = At;
    };
    if (IsYoYoInHand())
    {
        const FThrow& Throw = Throws[Page == 0 ? Variant : 0];
        Cue(Origin, 0.26f);
        Cue(Origin + Throw.WindUp, 0.21f, -0.46f);
        Cue(Origin + Throw.Release, Throw.FlickSeconds, 2.32f, true);
        Cue(Last, 1.46f, 2.32f);
    }
    if (Page == 1)
    {
        const FVector Base = Last;
        for (const FVector& Offset : Swings[Variant])
        {
            const FVector Point = Base + Offset;
            Cue(Point, FMath::Max(0.21, FVector::Distance(Last, Point) / 56.0));
        }
    }
    else if (Page == 2)
    {
        FVector Low = Last;
        Low.X = FMath::Min(Low.X, TabletopPlacement(0).X - 70.0);
        Low.Z = 73.0;
        Cue(Low + Rolls[Variant][0], 0.58f);
        Cue(Low + Rolls[Variant][1], Variant == 5 ? 0.94f : 0.72f);
        Cue(Last, 0.18f);
    }
    else if (Page == 3)
    {
        Cue(Last + Returns[Variant], 0.165f);
        Cue(Last, 2.04f);
        YoYoCues.Last().bWaitForCatch = true;
    }
    // Hand control blends back to the live grip after a demonstration.
    YoYoCues.Add({LatestYoYoGrip, 0.66f, false, true});
    YoYoCueStart = GetYoYoTrickGrip();
    YoYoCueElapsed = 0.0f;
    ClearYoYoTrail();
    YoYoTrailMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(TrailHues[Page]));
    UE_LOG(LogTemp, Display, TEXT("CHILDLIKE YOYO EXERCISE %d"), Index + 1);
    return true;
}

void UChildlikeToyScene::AdvanceYoYoTrick(float Dt)
{
    const FYoYoCue& Cue = YoYoCues[0];
    YoYoCueElapsed = FMath::Min(YoYoCueElapsed + Dt, Cue.Duration);
    const float Fraction = YoYoCueElapsed / Cue.Duration;
    // Maintain momentum throughout swings and give throws a fast finish.
    const float Alpha = Cue.bThrow ? Fraction * Fraction
        : Cue.bReturnToPlayer ? FMath::SmoothStep(0.0f, 1.0f, Fraction) : Fraction;
    const FTransform Goal = Cue.bReturnToPlayer ? LatestYoYoGrip : Cue.Grip;
    FTransform Pose;
    Pose.Blend(YoYoCueStart, Goal, Alpha);
    YoYoAnchorVelocity = ((Pose.GetLocation() - YoYoAnchor) / Dt).GetClampedToMaxSize(750.0);
    YoYoAnchor = Pose.GetLocation();
    YoYoWrist = Pose.GetRotation();
    if (Fraction >= 1.0f || (Cue.bWaitForCatch && IsYoYoInHand()))
    {
        if (Cue.bThrow && IsYoYoInHand())
        {
            YoYoPosition = YoYoAnchor - FVector::UpVector * 3.15;
            const FVector Flick = ((Goal.GetLocation() - YoYoCueStart.GetLocation()) * (2.0 / Cue.Duration))
                .GetClampedToMaxSize(750.0);
            FQuat Rotation = (Goal.GetRotation() * YoYoCueStart.GetRotation().Inverse()).GetNormalized();
            Rotation.EnforceShortestArcWith(FQuat::Identity);
            FVector Axis;
            double Angle;
            Rotation.ToAxisAndAngle(Axis, Angle);
            ReleaseYoYoAtGrip(Flick, Axis * (2.0 * Angle / Cue.Duration));
        }
        YoYoCueStart = Pose;
        YoYoCueElapsed = 0.0f;
        YoYoCues.RemoveAt(0, EAllowShrinking::No);
    }
}

void UChildlikeToyScene::ClearYoYoTrail()
{
    YoYoTrace.Reset();
    for (UStaticMeshComponent* Segment : YoYoTrail)
    {
        Segment->SetHiddenInGame(true);
    }
}

void UChildlikeToyScene::UpdateYoYoTrail(float Dt)
{
    constexpr float Lifetime = 0.30f;
    for (FYoYoTracePoint& Point : YoYoTrace)
    {
        Point.Age += Dt;
    }
    YoYoTrace.RemoveAll([](const FYoYoTracePoint& Point) { return Point.Age > Lifetime; });
    const bool bMoving = !IsYoYoInHand() && YoYoState != EYoYoState::Detached && YoYoVelocity.SizeSquared() > 200.0;
    if (bMoving && (YoYoTrace.IsEmpty() || (YoYoTrace.Last().Age >= 0.018f
        && !YoYoTrace.Last().Position.Equals(YoYoPosition, 0.65))))
    {
        if (YoYoTrace.Num() == UE_ARRAY_COUNT(YoYoTrail) + 1)
        {
            YoYoTrace.RemoveAt(0, EAllowShrinking::No);
        }
        YoYoTrace.Add({YoYoPosition, 0.0f});
    }
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(YoYoTrail); ++Index)
    {
        UStaticMeshComponent* Segment = YoYoTrail[Index];
        const bool bVisible = YoYoTrace.IsValidIndex(Index + 1);
        Segment->SetHiddenInGame(!bVisible);
        if (bVisible)
        {
            const FVector A = YoYoTrace[Index].Position;
            const FVector B = YoYoTrace[Index + 1].Position;
            const float Radius = 0.47f * (1.0f - YoYoTrace[Index].Age / Lifetime);
            Segment->SetWorldLocationAndRotation((A + B) * 0.5, FRotationMatrix::MakeFromZ(B - A).ToQuat());
            Segment->SetWorldScale3D(FVector(Radius / 50.0, Radius / 50.0, FVector::Distance(A, B) / 100.0));
        }
    }
}
