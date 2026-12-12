#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NightShiftProduct.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;

UENUM()
enum class EPackShape : uint8 { Box, Bag, Bar, Pillow, Cup, Can, Bottle, Carton, Wedge };

struct FPackDefinition {
    const TCHAR* Id;
    EPackShape Shape;
    float Width, Depth, Height;
};

UCLASS()
class NIGHTSHIFT_API ANightShiftProduct : public AActor {
    GENERATED_BODY()
public:
    ANightShiftProduct();
    static const FPackDefinition& Definition(int32 Type);
    void Init(int32 InType, FVector Base, float Yaw, FVector Stand, bool bSelectable);
    void Restore();
    void MarkAnomaly(bool bBad);
    FVector GripPoint() const;
    int32 Type=0;
    bool bPickable=false;
    bool bTaken=false;
    FVector StandingSpot=FVector::ZeroVector;
    FTransform ShelfTransform;
private:
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
    void BuildMesh();
};
