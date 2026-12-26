#include "NightShiftHuman.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace {
struct FCloseup {
    TArray<FVector> P,N;
    TArray<FVector2D> UV,Detail,Fit;
    TArray<int32> Index;

    void Submit(UProceduralMeshComponent* Mesh,int Slot) {
        if(auto* Section=Mesh->GetProcMeshSection(Slot); Section && Section->ProcVertexBuffer.Num()==P.Num()) {
            Mesh->UpdateMeshSection_LinearColor(Slot,P,N,UV,Detail,Fit,{},{},{},false);
            return;
        }
        Mesh->CreateMeshSection_LinearColor(Slot,P,Index,N,UV,Detail,Fit,{},{},{},false,false);
    }
};

// Reconstruct a curved surface from each skinned triangle. Projecting onto
// shared vertex tangent planes keeps adjacent patches joined across UV seams.
struct FSkinPoint {
    FVector Position, Normal, Bind;
    FVector2D Atlas;
};
void AddSkin(FCloseup& Out,const FSkinPoint (&V)[3]) {
    constexpr int Steps=3;
    int Grid[Steps+1][Steps+1];
    for(int A=0;A<=Steps;++A) for(int B=0;B<=Steps-A;++B) {
        double W[]={1.-(A+B)/double(Steps),A/double(Steps),B/double(Steps)};
        const auto Point=V[0].Position*W[0]+V[1].Position*W[1]+V[2].Position*W[2];
        const auto Rest=V[0].Bind*W[0]+V[1].Bind*W[1]+V[2].Bind*W[2];
        FVector Curved=Point,Normal=FVector::ZeroVector;
        for(int K=0;K<3;++K) {
            Normal+=V[K].Normal*W[K];
            const double Height=(Point-V[K].Position)|V[K].Normal;
            Curved-=V[K].Normal*(.43*W[K]*FMath::Clamp(Height,-.65,.65));
        }
        const int Base=Out.P.Add(Curved);
        Grid[A][B]=Base;
        Out.N.Add(Normal.GetSafeNormal());
        Out.UV.Add(V[0].Atlas*W[0]+V[1].Atlas*W[1]+V[2].Atlas*W[2]);
        Out.Detail.Emplace(Rest.X,Rest.Y);
        Out.Fit.Emplace(Rest.Z,.73+.27*FMath::SmoothStep(-1.6,.5,Rest.Z));
        if(A && B) Out.Index.Append({Grid[A-1][B],Grid[A][B-1],Base});
        if(A) Out.Index.Append({Grid[A-1][B],Base,Grid[A-1][B+1]});
    }
}

// Shape the gathered cloth around the wrist, forearm and elbow. Distances
// are in centimetres, with independent widths across and through the arm.
void BuildJacket(UProceduralMeshComponent* Mesh,FVector Wrist,FVector Start,const FQuat& Basis) {
    FCloseup Out;
    const FVector Back=-Basis.GetForwardVector(), Side=Basis.GetRightVector(), Up=Basis.GetUpVector();
    constexpr int Sides=80;
    const auto Ring=[&](double D,double Width,double Depth,double Shade) {
        const int Row=Out.P.Num();
        for(int K=0;K<=Sides;++K) {
            const double U=K/double(Sides), A=U*2*PI;
            const double C=FMath::Cos(A), S=FMath::Sin(A);
            // The seam follows the outside of the forearm. The cloth bunches
            // against the ribbed cuff and shifts around the bent elbow.
            const double Loose=FMath::SmoothStep(4.5,6.6,D);
            const double T=A+.26*FMath::SmoothStep(5.,29.,D);
            const double Line=D+.87*FMath::Sin(2*T+.12*D)+.63*FMath::Cos(3*T-.22*D);
            auto Crease=[&](double Center,double Radius) {
                return FMath::Exp(-FMath::Square((Line-Center)/Radius));
            };
            const double Fold=.36*Crease(7.5,1.17)-.53*Crease(9.2,.72)+.38*Crease(10.65,1.23)
                -.39*Crease(14.1,.94)+.36*Crease(15.8,1.69)-.57*Crease(22.,1.02)
                +.47*Crease(24.,1.34)-.57*Crease(26.,.94)+.51*Crease(28.,1.81);
            const double Ridge=.17*FMath::Cos(5*T+.28*D)+.11*FMath::Cos(7*T-.39*D)+.09*FMath::Sin(11*T+.16*D);
            const double Distort=(Fold+Ridge)*Loose;
            const double Turn=FMath::SmoothStep(3.,35.,D);
            const double Offset=D+.18*C+.07*S;
            const FVector Axis=Wrist+Back*Offset-FVector::UpVector*(2.5*Turn)+Side*(.74*Turn);
            const FVector Cross=Side*(C*(Width+Distort))+Up*(S*(Depth+Distort));
            Out.P.Add(Axis+Cross);
            Out.N.Add(Cross.GetSafeNormal());
            Out.UV.Emplace(U-.236,D);
            Out.Detail.Emplace(Shade*(1+Loose*.43*Fold),0);
            if(Row && K) {
                int I=Row+K, J=I-Sides-1;
                Out.Index.Append({J-1,I,I-1,J-1,J,I});
            }
        }
    };
    Ring(-.62,2.85,1.93,.31);
    Ring(-.47,3.55,2.52,.68);
    Ring(-.29,3.8,2.76,.96);
    Ring(.02,3.89,2.86,1.05);
    Ring(.25,3.84,2.81,.94);
    Ring(.45,3.76,2.76,.9);
    Ring(2.8,4.01,3.07,.97);
    Ring(3.88,4.22,3.3,.81);
    Ring(4.32,4.27,3.38,.49);
    Ring(4.49,4.48,3.53,.39);
    Ring(4.64,4.78,3.83,.71);
    Ring(4.93,4.95,4.,1.);
    Ring(5.4,5.02,4.17,1.);
    Ring(5.74,4.93,4.12,.79);
    for(double D=6;D<34;D+=.4) {
        const double Bulge=FMath::SmoothStep(6.,22.,D)-.37*FMath::SmoothStep(22.,29.,D);
        Ring(D,5.01+1.57*Bulge,4.21+1.54*Bulge,1.);
    }
    Ring(40,6.54,5.86,1.);
    Ring(FMath::Max(55.,(Wrist-Start).Size()+14),7.3,6.68,1.);
    // Use the surface derivatives, including the radial changes in each fold.
    for(int I=0;I<Out.P.Num();++I) {
        const int K=I%(Sides+1), Base=I-K;
        const FVector Circ=Out.P[Base+(K+1)%Sides]-Out.P[Base+(K+Sides-1)%Sides];
        const FVector Axis=Out.P[Out.P.IsValidIndex(I+Sides+1)?I+Sides+1:I]-Out.P[Base?I-Sides-1:I];
        Out.N[I]=(Axis^Circ).GetSafeNormal();
    }
    Out.Submit(Mesh,1);
}
}

void ANightShiftHuman::DrawClerkArm(UProceduralMeshComponent* Mesh,FVector Start,FVector Wrist,FRotator Facing,float Grip,bool Key) {
    if(!bRawSourceReady) return;
    for(const auto& Chain:Digits[1]) for(int B:Chain) if(!Rest.IsValidIndex(B)) return;
    const FVector Origin=RestComponent[Hand[1]].GetLocation();
    auto Base=[&](int D){return RestComponent[Digits[1][D][0]].GetLocation()-Origin;};
    const FVector X=(Base(1)+Base(2)+Base(3)+Base(4)).GetSafeNormal();
    const FVector Across=Base(4)-Base(1);
    const FVector Side=(Across-X*(X|Across)).GetSafeNormal();
    const FVector NormalAxis=X^Side;
    const FVector Z=(NormalAxis|Base(0))>0?-NormalAxis:NormalAxis;
    auto Project=[&](FVector V){return FVector(V|X,V|Side,V|Z);};
    Local=Rest;
    // Each digit meets a different radius. The index opposes the thumb
    // on the flat key bow, while the little finger trails the receiver grip.
    for(int D=0;D<5;++D) {
        const double Delay=Key?0.:.046*D;
        const double Close=FMath::SmoothStep(Delay,1.,double(Grip));
        for(int J=0;J<3;++J) {
            const int B=Digits[1][D][J];
            const auto Axis=[&](FVector V){return RestComponent[B].GetRotation().UnrotateVector(V);};
            const double Wrap[][3]={{.86,.68,.78},{.93,.74,.72},{.82,.73,.77},{.43,.68,.79}};
            const double Pinch[][3]={{.39,.83,.62},{.86,1.12,.74},{.93,1.14,.86},{.92,1.21,.86}};
            const double ThumbPitch[]={Key?-.26:.57,Key?.05:-.47,Key?.18:-.37};
            const double ThumbRoll[]={Key?.16:.58,Key?.13:.10,.06};
            const double ThumbYaw[]={Key?.085:.12,Key?.02:.01,.04};
            FQuat Bend;
            if(D==0) {
                Bend=FQuat(Axis(X^Side),ThumbYaw[J]*Close)*FQuat(Axis(Z^X),ThumbPitch[J]*Close)
                    *FQuat(Axis(Side^Z),ThumbRoll[J]*Close);
            } else {
                const double Flex=(Key?Pinch:Wrap)[D-1][J];
                const double Fan=Key?(D==1?.55:D==2?.18:.06):(D-2.5)*.064*(1.-Close);
                Bend=FQuat(Axis(X^Side),J==0?Fan:0.)*FQuat(Axis(Z^X),FMath::Lerp(.08,Flex,Close));
            }
            Local[B].SetRotation(Rest[B].GetRotation()*Bend);
        }
    }
    Rebuild();
    for(int B=0;B<SourceDeltas.Num();++B) SourceDeltas[B]=RestComponent[B].Inverse()*Component[B];
    const FQuat Pose=Facing.Quaternion();
    const FQuat Sleeve=FQuat::FindBetweenNormals(Facing.Vector(),(Wrist-Start).GetSafeNormal())*Pose;
    const auto& BodyPart=SourceSections[0];
    FCloseup Skin;
    // The E6 hand is a contiguous UV island with an open ring at the wrist.
    // Share normals by source vertex, including along the thumb web.
    TArray<int32> Corners;
    TArray<FVector> Smooth;
    Smooth.Init(FVector::ZeroVector,SourceVertices.Num());
    for(int I=0;I<BodyPart.Indices.Num();I+=3) {
        bool Include=true;
        for(int J=0;J<3;++J) {
            const int Corner=BodyPart.Indices[I+J];
            if(BodyPart.UVs[Corner].Y<.84) { Include=false; break; }
            const FVector V=Project(SourceVertices[BodyPart.CornerVertices[Corner]].RestPosition-Origin);
            if(V.X<-2 || FMath::Abs(V.Y)>8 || FMath::Abs(V.Z)>8) { Include=false; break; }
        }
        if(!Include) continue;
        for(int J=0;J<3;++J) {
            const int Corner=BodyPart.Indices[I+J];
            Corners.Add(Corner);
            Smooth[BodyPart.CornerVertices[Corner]]+=BodyPart.RestNormals[Corner];
        }
    }
    for(int I=0;I<Corners.Num();I+=3) {
        FSkinPoint Tri[3];
        for(int J=0;J<3;++J) {
            const int Corner=Corners[I+J], Index=BodyPart.CornerVertices[Corner];
            const auto& V=SourceVertices[Index];
            FVector Point=FVector::ZeroVector, Normal=FVector::ZeroVector;
            for(const auto& W:V.Weights) {
                Point+=SourceDeltas[W.Bone].TransformPosition(V.RestPosition)*W.Weight;
                Normal+=SourceDeltas[W.Bone].TransformVectorNoScale(Smooth[Index])*W.Weight;
            }
            const FVector Bind=Project(V.RestPosition-Origin);
            const FQuat Frame=FQuat::Slerp(Sleeve,Pose,FMath::SmoothStep(.1,5.7,Bind.X));
            Tri[J]={Wrist+Frame.RotateVector(Project(Point-Origin)),Frame.RotateVector(Project(Normal)).GetSafeNormal(),
                Bind,BodyPart.UVs[Corner]};
        }
        AddSkin(Skin,Tri);
    }
    Skin.Submit(Mesh,0);
    BuildJacket(Mesh,Wrist,Start,Sleeve);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClerkSurfaceTest,"NightShift.Clerk.SkinSurface",EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FClerkSurfaceTest::RunTest(const FString& Parameters) {
    // All nine sub-triangles must cover the original patch with the same winding.
    const FVector Up=FVector::UpVector;
    const FSkinPoint Corners[]={
        {FVector::ZeroVector,Up,FVector::ZeroVector,{0,0}},
        {FVector::ForwardVector,Up,FVector::ForwardVector,{1,0}},
        {FVector::RightVector,Up,FVector::RightVector,{0,1}}
    };
    FCloseup Surface;
    AddSkin(Surface,Corners);
    TestEqual(TEXT("Triangles"),Surface.Index.Num(),27);
    double TwiceArea=0;
    for(int I=0;I<Surface.Index.Num();I+=3) {
        const FVector A=Surface.P[Surface.Index[I]], B=Surface.P[Surface.Index[I+1]], C=Surface.P[Surface.Index[I+2]];
        const double Area=((B-A)^(C-A))|Up;
        TestTrue(TEXT("Consistent face orientation"),Area>0);
        TwiceArea+=Area;
    }
    TestTrue(TEXT("No holes in patch"),FMath::IsNearlyEqual(TwiceArea,1.,1.e-6));
    return true;
}
#endif
