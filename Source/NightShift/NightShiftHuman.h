#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RegularGait.h"
#include "NightShiftHuman.generated.h"

class UPoseableMeshComponent;
class USkeletalMesh;
class UProceduralMeshComponent;

// A visible, skinned human driven by the existing deterministic shopping state machine.
// The reference skeleton and IK are kept local to this actor.
UCLASS()
class NIGHTSHIFT_API ANightShiftHuman : public AActor {
    GENERATED_BODY()
public:
    ANightShiftHuman();
    bool Init(int32 Profile);
    void SetDread(float Stare,float Scream,float Smile,float Twist) {
        Fixation=Stare; Gape=Scream; Grin=Smile; HeadRoll=Twist;
    }
    void SetVault(float Load,float Air) { VaultLoad=Load; VaultAir=Air; }
    void PoseCaptive(FVector Face,FVector Shelf,FVector Eye,float Time,float Speech);
    void ReverseHead(float Progress) { Reversal=Progress; }
    void OfferMilk(FVector Base,float Reach,float Grip);
    void SetBlackTears(float Amount);
    void SetPossession(float Amount);
    FVector HeadWorld() const;
    void DrawClerkArm(UProceduralMeshComponent* Mesh,FVector Start,FVector Wrist,FRotator Facing,float Grip,bool Key);
    void SetGrasp(float Reach,float Bend,int32 Side,float Grip) {
        Extension=Reach;
        Crouch=Bend;
        GripSide=Side;
        GripAmount=Grip;
    }
    void SetAnxiety(float Glance,float Accent) {
        Anxious=true;
        ShoulderCheck=Glance;
        Pleading=Accent;
    }
    void SetExpression(float Amplitude,float Wait,float Emphasis) {
        Speaking=Amplitude;
        TillTime=Wait;
        Stress=Emphasis;
    }
    void Pose(FVector Ground, float Yaw, float Cycle, bool Walking,
              bool Reaching, FVector ReachWorld, bool Holding,
              bool HeadAnomaly, bool HandAnomaly, float IdleTime);
    FVector PalmWorld(int32 Side) const;
    FTransform GripFrame(int32 Side) const;
    FTransform PhoneFrame() const;
    FVector WristWorld(int32 Side) const;
    void SetBlinkSuppressed(bool bSuppress) { bBlinkSuppressed=bSuppress; }
    void PoseHands(FVector Ground,float Yaw,float Cycle,bool Walking,bool UseLeft,FVector LeftTarget,bool UseRight,FVector RightTarget,bool Reaching,float IdleTime,int32 Profile,float Gait,bool LookAt,FVector LookTarget,bool Running,float DeltaTime,bool CheckingPhone,bool WaitingAtTill);
private:
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FaceMaterial;
    float Fixation=0,Gape=0,Grin=0,HeadRoll=0;
    float TearAmount=0,Reversal=0;
    float VaultLoad=0,VaultAir=0;
    float Extension=0,Crouch=0,GripAmount=0;
    int32 GripSide=INDEX_NONE;
    bool Anxious=false;
    float ShoulderCheck=0, Pleading=0;
    float Speaking=0, TillTime=0, Stress=0;
    int32 Jaw=INDEX_NONE, LowerLip=INDEX_NONE, UpperLip=INDEX_NONE;
    float SmoothedLook=0.f, SmoothedTilt=0.f;
    float BlinkStart=2.1f, BlinkDuration=.19f;
    bool bBlinkSuppressed=false;
    FRandomStream FaceRandom;
    int32 UpperLid[2]={INDEX_NONE,INDEX_NONE}, LowerLid[2]={INDEX_NONE,INDEX_NONE};
    int32 Brow[2]={INDEX_NONE,INDEX_NONE}, Eye[2]={INDEX_NONE,INDEX_NONE};
    int32 MouthCorner[2]={INDEX_NONE,INDEX_NONE};
    int32 Thumb[2]={INDEX_NONE,INDEX_NONE};
    FVector RestFingerAxis[2]={FVector::ForwardVector,FVector::ForwardVector};
    FVector RestPalmNormal[2]={FVector::UpVector,FVector::UpVector};
    int32 FindFaceBone(int32 Side,const TArray<FString>& Aliases) const;
    void OrientHand(int32 Side,FVector FingerDirection,FVector PalmNormal,double Weight);
    float HandBlend[2]={0.f,0.f};
    FVector HandGoal[2]={FVector::ZeroVector,FVector::ZeroVector};
    float ReachBlend=0.f;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> RawVisual;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Glasses;
    void FitGlasses();
    FRegularGait RegularGait;
    void PlantRegularFeet(float Yaw);
    int32 Toe[2]={INDEX_NONE,INDEX_NONE};
    struct FSourceInfluence { int32 Bone; float Weight; };
    struct FSourceVertex { FVector RestPosition; FVector Morph[10]; TArray<FSourceInfluence> Weights; };
    struct FSourceSection { TArray<int32> CornerVertices; TArray<FVector> RestNormals, Positions, Normals; TArray<FVector2D> UVs; TArray<int32> Indices; };
    TArray<FSourceVertex> SourceVertices;
    FSourceSection SourceSections[2];
    TArray<int32> SoleVertices;
    TArray<FVector> SourcePosed;
    TArray<FTransform> SourceDeltas;
    bool bRawSourceReady=false;
    float RawBlink=0.f,RawSmile=0.f, Concentration=0.f, Surprise=0.f, Lips=0.f;
    bool InitRawSource();
    void UpdateRawSource(bool Create=false);
    int32 CustomerProfile=0;
    float LastFaceTime=0.f, BlinkAge=-1.f;
    int32 Neck=INDEX_NONE;
    int32 Digits[2][5][3];
    FVector DigitFlexAxis[2][5][3];
    void CalibrateDigits();
    void PosePhoneGrip(float Weight,float Time);
    void CalibratePhoneContact();
    FQuat PhoneJointPose[5][3];
    bool bPhoneContactReady=false;
    struct FMotionClip { int32 Frames=0; TArray<int32> Bones; TArray<FQuat> Rotations; bool Ready() const { return Frames>1 && Bones.Num()>0 && Rotations.Num()==Frames*Bones.Num(); } };
    FMotionClip WalkClip, IdleClip;
    bool LoadMotion(int32 Profile,const TCHAR* Kind,FMotionClip& Out);
    void SampleMotion(const FMotionClip& Clip,double Phase,double Weight);
    int32 Cheek[2]={INDEX_NONE,INDEX_NONE};
    FVector LidUpperDelta[2]={FVector::ZeroVector,FVector::ZeroVector};
    FVector LidLowerDelta[2]={FVector::ZeroVector,FVector::ZeroVector};
    void PoseFace(float Time,int32 Profile,bool CheckingPhone,bool WaitingAtTill);
    void OffsetBone(int32 Bone,FVector Delta);
    int32 Spine=INDEX_NONE, Pelvis=INDEX_NONE;
    int32 Finger[2]={INDEX_NONE,INDEX_NONE};
    UPROPERTY() TObjectPtr<UPoseableMeshComponent> TurnHair;
    void FollowReversedHead();
    UPROPERTY() TObjectPtr<UPoseableMeshComponent> ShelfArm;
    void AddWeddingBand(UPoseableMeshComponent* Wearer);
    UPROPERTY() TObjectPtr<UPoseableMeshComponent> Body;
    UPROPERTY() TObjectPtr<USkeletalMesh> Model;
    TArray<FTransform> Rest, Local, Component, RestComponent;
    TArray<int32> Parents;
    int32 Head=INDEX_NONE, Arm[2]={INDEX_NONE,INDEX_NONE}, Elbow[2]={INDEX_NONE,INDEX_NONE},
          Hand[2]={INDEX_NONE,INDEX_NONE}, Thigh[2]={INDEX_NONE,INDEX_NONE},
          Knee[2]={INDEX_NONE,INDEX_NONE}, Foot[2]={INDEX_NONE,INDEX_NONE};
    double Scale=1, FloorOffset=0, ForwardYaw=0;
    FVector Forward=FVector::ForwardVector, Right=FVector::RightVector;
    int32 Find(const FString& Suffix) const;
    void Rebuild();
    void Aim(int32 Bone, int32 Child, FVector Target);
    void Solve(int32 A,int32 B,int32 C,FVector Target,FVector Pole);
};
