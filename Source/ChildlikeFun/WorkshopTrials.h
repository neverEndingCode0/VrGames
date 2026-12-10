#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "WorkshopTrials.generated.h"

class UChildlikeToyScene;

UCLASS()
class UWorkshopTrialRecord : public USaveGame
{
    GENERATED_BODY()

public:
    UPROPERTY(SaveGame)
    int32 BestMilliseconds = 0;
};

class FWorkshopTrials
{
public:
    enum class EPhase : uint8 { Free, Playing, Cleared, Results };
    enum class EEvent : uint8 { None, Progress, Cleared, Missed };

    static constexpr int32 RoundCount = 4;
    static constexpr int32 CarGateCount = 2;
    static constexpr float TopSeconds = 2.0f;
    static constexpr int32 YoYoReturns = 2;
    static constexpr int32 CubeFirstFace = 4;
    static constexpr int32 CubeSecondFace = 1;

    void LoadRecord();
    void Start(UChildlikeToyScene& Toys, int32 StartRound = 0, float CheckpointSeconds = 0.0f);
    void StartTopChallenge(UChildlikeToyScene& Toys, bool bPrecision);
    bool IsStandaloneTop() const { return bStandaloneTop; }
    bool IsPrecisionTop() const { return bPrecisionTop; }
    void Retry(UChildlikeToyScene& Toys);
    void Next(UChildlikeToyScene& Toys);
    void Leave(UChildlikeToyScene& Toys);
    EEvent Update(UChildlikeToyScene& Toys, int32 HeldToy, float Dt);

    EPhase Phase = EPhase::Free;
    int32 GetToy() const;
    int32 GetRound() const { return Round; }
    int32 GetProgress() const { return Progress; }
    float GetSpinTime() const { return SpinSeconds; }
    bool DidMiss() const { return bMissedGate; }
    float GetRunSeconds() const { return RunSeconds; }
    float GetBestSeconds() const { return BestMilliseconds * 0.001f; }
    bool IsNewRecord() const { return bNewRecord; }

private:
    void SaveBestTime();
    int32 Round = 0;
    int32 Progress = 0;
    int32 BestMilliseconds = 0;
    float RunSeconds = 0;
    float SpinSeconds = 0;
    float SleepSeconds = 0;
    float RecentWheelRPM = 0;
    bool bNewRecord = false;
    bool bMissedGate = false;
    bool bCarWasRollingOnTable = false;
    bool bStandaloneTop = false;
    bool bPrecisionTop = false;
    FVector LastCarPosition = FVector::ZeroVector;
};
