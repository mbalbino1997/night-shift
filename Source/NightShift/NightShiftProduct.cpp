#include "NightShiftProduct.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/Engine.h"

namespace {
const FPackDefinition Catalog[]={
    {TEXT("chips"), EPackShape::Bag, 18.00f, 6.00f, 25.00f},
    {TEXT("pretzel"), EPackShape::Bag, 16.00f, 6.00f, 22.00f},
    {TEXT("gummies"), EPackShape::Bag, 12.00f, 4.00f, 16.00f},
    {TEXT("chocolate"), EPackShape::Bar, 6.00f, 2.00f, 14.00f},
    {TEXT("ramen"), EPackShape::Pillow, 15.00f, 5.00f, 12.00f},
    {TEXT("cupnoodle"), EPackShape::Cup, 10.00f, 10.00f, 12.00f},
    {TEXT("pasta"), EPackShape::Box, 8.00f, 5.00f, 23.00f},
    {TEXT("cereal"), EPackShape::Box, 19.00f, 6.00f, 28.00f},
    {TEXT("cookies"), EPackShape::Bag, 15.00f, 6.00f, 20.00f},
    {TEXT("crackers"), EPackShape::Box, 13.00f, 6.00f, 20.00f},
    {TEXT("soup"), EPackShape::Can, 7.50f, 7.50f, 11.00f},
    {TEXT("mac"), EPackShape::Box, 11.00f, 5.00f, 18.00f},
    {TEXT("cola"), EPackShape::Can, 6.60f, 6.60f, 12.20f},
    {TEXT("diet"), EPackShape::Can, 6.60f, 6.60f, 12.20f},
    {TEXT("energy"), EPackShape::Can, 6.00f, 6.00f, 16.00f},
    {TEXT("water"), EPackShape::Bottle, 6.50f, 6.50f, 21.00f},
    {TEXT("milk"), EPackShape::Carton, 9.00f, 9.00f, 23.00f},
    {TEXT("chocmilk"), EPackShape::Bottle, 7.00f, 7.00f, 17.00f},
    {TEXT("juice"), EPackShape::Carton, 9.00f, 7.00f, 21.00f},
    {TEXT("yogurt"), EPackShape::Cup, 8.00f, 8.00f, 7.00f},
    {TEXT("sandwich"), EPackShape::Wedge, 13.00f, 6.00f, 14.00f},
    {TEXT("eggs"), EPackShape::Box, 18.00f, 11.00f, 7.00f},
    {TEXT("coffee"), EPackShape::Bottle, 7.00f, 7.00f, 19.00f},
    {TEXT("cheese"), EPackShape::Pillow, 13.00f, 3.00f, 14.00f},
    {TEXT("jerky"), EPackShape::Bag, 13.00f, 4.00f, 20.00f},
    {TEXT("lemon"), EPackShape::Can, 6.60f, 6.60f, 12.20f},
    {TEXT("sports"), EPackShape::Bottle, 7.00f, 7.00f, 22.00f},
    {TEXT("icecream"), EPackShape::Cup, 10.00f, 10.00f, 11.00f},
};
struct FRing { double Z, X, Y, Exponent; };
double PowSigned(double V,double E){ return FMath::Sign(V)*FMath::Pow(FMath::Abs(V),E); }
}
ANightShiftProduct::ANightShiftProduct() {
    Mesh=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Package"));
    SetRootComponent(Mesh);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    PrimaryActorTick.bCanEverTick=false;
}
const FPackDefinition& ANightShiftProduct::Definition(int32 T) {
    return Catalog[FMath::Clamp(T,0,static_cast<int32>(UE_ARRAY_COUNT(Catalog))-1)];
}
void ANightShiftProduct::Init(int32 InType,FVector Base,float Yaw,FVector Stand,bool bSelectable) {
    Type=InType; StandingSpot=Stand; bPickable=bSelectable;
    SetActorLocationAndRotation(Base,FRotator(0,Yaw,0));
    ShelfTransform=GetActorTransform();
    BuildMesh();
}
void ANightShiftProduct::Restore() {
    bTaken=false; SetActorTransform(ShelfTransform); SetActorHiddenInGame(false);
    Mesh->SetCastShadow(false);
}
void ANightShiftProduct::MarkAnomaly(bool bBad) {
    SetActorScale3D(bBad?FVector(1,1,1.65):FVector::OneVector);
}
FVector ANightShiftProduct::GripPoint() const {
    return GetActorLocation()+FVector(0,0,Definition(Type).Height*.48*GetActorScale3D().Z);
}
void ANightShiftProduct::BuildMesh() {
    const auto& P=Definition(Type);
    TArray<FRing> Rings;
    auto R=[&](double Z,double X,double Y,double E){Rings.Add({Z*P.Height,X*P.Depth*.5,Y*P.Width*.5,E});};
    switch(P.Shape) {
    case EPackShape::Bag:
        R(0,.18,.91,.46); R(.035,.27,.98,.44); R(.10,.82,.93,.62); R(.30,1,1,.65); R(.65,.94,1,.62); R(.90,.73,.92,.6); R(.96,.22,.98,.45); R(1,.17,.94,.45); break;
    case EPackShape::Pillow:
        R(0,.25,.95,.45); R(.08,.72,1,.55); R(.40,1,.97,.65); R(.72,.93,.98,.65); R(.92,.66,1,.55); R(1,.22,.95,.45); break;
    case EPackShape::Can:
        R(0,.84,.84,1); R(.025,.93,.93,1); R(.07,1,1,1); R(.91,1,1,1); R(.96,.87,.87,1); R(.974,.91,.91,1); R(.996,.91,.91,1); R(1,.85,.85,1); R(.982,.79,.79,1); break;
    case EPackShape::Bottle:
        R(0,.82,.82,1); R(.04,.97,.97,1); R(.12,1,1,1); R(.18,.95,.95,1); R(.55,.95,.95,1); R(.70,1,1,1); R(.82,.72,.72,1); R(.89,.38,.38,1); R(.91,.42,.42,1); R(.92,.37,.37,1); R(.927,.47,.47,1); R(.936,.47,.47,1); R(.942,.43,.43,1); R(.951,.47,.47,1); R(.992,.47,.47,1); R(1,.42,.42,1); break;
    case EPackShape::Cup:
        R(0,.65,.65,1); R(.06,.68,.68,1); R(.88,.95,.95,1); R(.91,1,1,1); R(.98,1,1,1); R(1,.95,.95,1); break;
    case EPackShape::Carton:
        R(0,.97,.97,.13); R(.025,1,1,.13); R(.78,1,1,.13); R(.81,.98,.98,.13); R(.94,.12,.98,.13); R(1,.12,.98,.13); break;
    case EPackShape::Wedge:
        R(0,1,1,.14); R(.08,1,1,.14); R(.90,.9,.13,.14); R(1,.85,.05,.14); break;
    default:
        R(0,.91,.93,.16); R(.025,1,1,.13); R(.975,1,1,.13); R(1,.91,.93,.16); break;
    }
    const bool Foil=P.Shape==EPackShape::Bag || P.Shape==EPackShape::Pillow;
    const int N=Foil || P.Shape==EPackShape::Bottle?48:32;
    const double Seed=FMath::Fmod(ShelfTransform.GetLocation().X*.73+ShelfTransform.GetLocation().Y*.11,2*PI);
    TArray<FVector> V,Normals;
    TArray<FVector2D> UV,EmptyUV;
    TArray<int32> Tri;
    TArray<FLinearColor> Colors;
    TArray<FProcMeshTangent> Tangents;
    // Reserve all side and cap vertices, including duplicated seam vertices.
    const int32 VertexCount=(Rings.Num()+2)*(N+1)+2;
    V.Reserve(VertexCount); Normals.Reserve(VertexCount); UV.Reserve(VertexCount);
    Colors.Reserve(VertexCount); Tangents.Reserve(VertexCount);
    Tri.Reserve((Rings.Num()-1)*N*6+2*N*3);
    for(int K=0;K<Rings.Num();++K) {
        const auto& Q=Rings[K];
        for(int I=0;I<=N;++I) {
            const double U=static_cast<double>(I)/N;
            const double A=PI+2.0*PI*U;
            const double Cosine=FMath::Cos(A), Sine=FMath::Sin(A);
            const double X=Q.X*PowSigned(FMath::Abs(Cosine)<1.e-6?0.0:Cosine,Q.Exponent);
            const double Y=Q.Y*PowSigned(FMath::Abs(Sine)<1.e-6?0.0:Sine,Q.Exponent);
            const double Height=Q.Z/P.Height;
            FVector Vertex(X,Y,Q.Z);
            if(Foil) {
                // Heat seals stay pinched. Wrinkles widen towards the crimp.
                const double Ripple=FMath::Sin(9*A+Height*3+Seed)+.52*FMath::Sin(16*A-Height*6);
                const double Fold=.035+.076*FMath::Square(2*Height-1.);
                Vertex.X*=1.+Ripple*Fold;
                Vertex.Y+=.21*FMath::Sin(Height*4.+Seed);
                if(K==Rings.Num()-1 && (I%2)) Vertex.Z-=.11;
            }
            if(P.Shape==EPackShape::Bottle && K>=Rings.Num()-3 && I%2) {
                Vertex.X*=.958;
                Vertex.Y*=.958;
            }
            V.Add(Vertex);
            // Smooth curved sides; flatter face normals on cartons and boxes.
            const double C=FMath::Cos(A), S=FMath::Sin(A);
            FVector Normal(PowSigned(C,2.0-Q.Exponent)/FMath::Max(Q.X,.01),PowSigned(S,2.0-Q.Exponent)/FMath::Max(Q.Y,.01),0);
            Normal.Normalize(); Normals.Add(Normal);
            double Wrap=1.0-U;
            if(Q.Exponent<.9) {
                const double Corner=FMath::Pow(.5,.5*Q.Exponent);
                const double Horizontal=Y/(Q.Y*Corner);
                const double Depth=X/(Q.X*Corner);
                if(FMath::Abs(Sine)<=FMath::Abs(Cosine)) {
                    if(Cosine>0) Wrap=.5-Horizontal*.178;
                    else Wrap=(U<.5?1.0:0.0)+Horizontal*.178;
                } else Wrap=Sine<0?.75-Depth*.072:.25+Depth*.072;
            }
            UV.Add(FVector2D(Wrap,1.-Height));
            const float Contact=.57f+.43f*FMath::SmoothStep(0.f,.099f,float(Height));
            const float Seam=Foil && (Height<.06 || Height>.94)?.81f:1.f;
            const float Shade=Contact*Seam;
            Colors.Add(FLinearColor(Shade,Shade,Shade));
            Tangents.Add(FProcMeshTangent(Normal.Y,-Normal.X,0));
        }
    }
    // Tilt the normals with the bottle shoulder, carton folds and irregular film.
    for(int K=0;K<Rings.Num();++K) for(int I=0;I<=N;++I) {
        const int J=K*(N+1)+I;
        const FVector Rise=V[FMath::Min(K+1,Rings.Num()-1)*(N+1)+I]-V[FMath::Max(0,K-1)*(N+1)+I];
        FVector Around=FVector::UpVector^Normals[J];
        if(Foil || P.Shape==EPackShape::Bottle)
            Around=(V[K*(N+1)+(I+1)%N]-V[K*(N+1)+(I+N-1)%N]).GetSafeNormal();
        const FVector Tilt=(Around^Rise).GetSafeNormal();
        if(!Tilt.IsNearlyZero()) {
            Normals[J]=Tilt;
            Tangents[J]=FProcMeshTangent(-Around,false);
        }
    }
    for(int K=0;K<Rings.Num()-1;++K) for(int I=0;I<N;++I) {
        const int A=K*(N+1)+I,B=A+1,C=A+N+1,D=C+1;
        Tri.Append({A,C,B,B,C,D});
    }
    // Closed top and bottom; map to the matching top/bottom band of the printed wrap.
    for(int Side=0;Side<2;++Side) {
        const int Ring=Side?Rings.Num()-1:0;
        const int Center=V.Num();
        V.Add(FVector(0,0,Rings[Ring].Z)); Normals.Add(Side?FVector::UpVector:-FVector::UpVector);
        UV.Add(FVector2D(.5,Side?.012:.988)); Colors.Add(FLinearColor::White); Tangents.Add(FProcMeshTangent(1,0,0));
        const int First=V.Num();
        for(int I=0;I<=N;++I) {
            // TArray::Add rejects references to its own storage, even with capacity reserved.
            const FVector CapVertex=V[Ring*(N+1)+I];
            V.Add(CapVertex); Normals.Add(Side?FVector::UpVector:-FVector::UpVector);
            UV.Add(FVector2D(1.0-static_cast<double>(I)/N,Side?.02:.98)); Colors.Add(FLinearColor::White); Tangents.Add(FProcMeshTangent(1,0,0));
        }
        for(int I=0;I<N;++I) { if(Side) Tri.Append({Center,First+I+1,First+I}); else Tri.Append({Center,First+I,First+I+1}); }
    }
    Mesh->CreateMeshSection_LinearColor(0,V,Tri,Normals,UV,EmptyUV,EmptyUV,EmptyUV,Colors,Tangents,false,false);
    const FString Name=FString::Printf(TEXT("M_%s"),P.Id);
    const FString Path=FString::Printf(TEXT("/Game/GeneratedProducts/%s.%s"),*Name,*Name);
    if(auto* Mat=LoadObject<UMaterialInterface>(nullptr,*Path)) Mesh->SetMaterial(0,Mat);
    else UE_LOG(LogTemp,Error,TEXT("Missing generated product material %s. Run BuildAndRun.ps1."),*Path);
}
