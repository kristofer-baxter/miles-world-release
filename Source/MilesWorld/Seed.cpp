#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"

namespace
{
    FIntVector SeedCell(FVector P)
    {
        return {FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),FMath::FloorToInt32(P.Z)};
    }
    constexpr float LandTime=4.2f, BirthEnd=7.8f;
    float SeedBeat(float T)
    {
        float Phase=FMath::Fmod(T,1.06f);
        auto Pulse=[&](float Peak){return FMath::Exp(-FMath::Square((Phase-Peak)*12));};
        return Pulse(.19f)+.56f*Pulse(.42f);
    }
}

void AValePawn::BeginSeed()
{
    using namespace Vale;
    SeedTime=0;
    // Leave the sky visible. Keep the simulation and the real terrain untouched.
    TInlineComponentArray<UProceduralMeshComponent*> Parts(this);
    for(auto* Part:Parts)if(Part->IsVisible() && !Part->ComponentHasTag(TEXT("Skyline"))){
        SeedHidden.Add(Part);Part->SetVisibility(false);
    }
    auto MakePart=[this](){
        auto* Part=NewObject<UProceduralMeshComponent>(this);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->RegisterComponent();
        return Part;
    };
    SeedHeart=MakePart();SeedGround=MakePart();
    Mesh Jewel,GroundMesh;
    const TCHAR* Rows[]={TEXT("  ##   ##  "),TEXT(" #### #### "),TEXT("###########"),
        TEXT("###########"),TEXT(" ######### "),TEXT("  #######  "),TEXT("   #####   "),TEXT("    ###    "),TEXT("     #     ")};
    const int CoreWidth[]={0,0,2,2,2,1,0,-1,-1};
    for(int R=0;R<9;R++)for(int I=0;I<11;I++){
        if(Rows[R][I]!='#')continue;
        int Band=FMath::Abs(I-5)+FMath::Abs(R-3);
        FVector P(0,(I-5)*10,(4-R)*10);
        FColor Tone=(FMath::Abs(I-5)<=CoreWidth[R] && R>=2 && (R!=2 || I!=5))?FColor(255,94,21,230):R<4?FColor(248,17,33,165):FColor(138,2,12,110);
        if((R==1 && I==2)||(R==2 && I==1))Tone=FColor(255,210,130,255);
        Jewel.Box(P,FVector(Band<4?18:Band<6?12:6,4.94,4.94),Tone);
    }
    Jewel.Finish(SeedHeart,0,Land);
    // Each cube uses the actual seeded terrain and atlas. Only animate the visible shell.
    const FIntVector Root=SeedCell(Data->Feet);
    FRandomStream Rng(WorldSeed);
    for(int X=-16;X<=16;X++)for(int Y=-16;Y<=16;Y++){
        float Radius=FMath::Sqrt(float(X*X+Y*Y));
        if(Radius>16)continue;
        int Depth=0;
        for(int Z=Height-1;Z>=Root.Z-12 && Depth<2;Z--){
            FIntVector Cell(Root.X+X,Root.Y+Y,Z);
            int B=At(Cell);
            if(!B){Depth=0;continue;}
            if(B!=Needles && B!=Birch && B!=Cedar)Depth++;
            FVector Center=FVector(Cell)*100+FVector(50);
            for(int Side=0;Side<6;Side++)
                GroundMesh.Face(Center,FVector(50),Side,Tile(B,Side==4?1:Side==5?-1:0),FColor(247,247,247,18));
            FVector Offset=FVector(X,Y,0)*Rng.FRandRange(14.f,30.f);
            Offset.Z=-Rng.FRandRange(340.f,870.f);
            SeedBlocks.Add({Center,Offset,.76f+Radius*.146f+float(Rng.FRandRange(0.f,.31f))});
        }
    }
    GroundMesh.Finish(SeedGround,0,Land);
    SeedVertices=MoveTemp(GroundMesh.Vertices);
    SeedPose.SetNumUninitialized(SeedVertices.Num());
    Explorer->SetWorldLocationAndRotation(Data->Feet*100,FRotator(0,Data->Look.Yaw,0));
    TickSeed(0,false);
}

void AValePawn::RevealLand()
{
    if(!SeedGround)return;
    SeedGround->DestroyComponent();SeedGround=nullptr;
    SeedBlocks.Empty();SeedPose.Empty();SeedVertices.Empty();
    for(auto Part:SeedHidden)if(Part.IsValid())Part->SetVisibility(true);
    SeedHidden.Empty();
    Forearm->SetVisibility(false);Held->SetVisibility(false);Guard->SetVisibility(false);Cord->SetVisibility(false);
    Explorer->SetVisibility(false,true);
}

void AValePawn::TickSeed(float Dt,bool Skip)
{
    SeedTime+=Dt;
    if(Skip || SeedTime>=BirthEnd){
        RevealLand();
        SeedHeart->DestroyComponent();SeedHeart=nullptr;
        Explorer->SetWorldScale3D(FVector::OneVector);
        Explorer->SetVisibility(false,true);
        MineLight->SetVisibility(false);
        Third=false;SeedTime=-1;Delay=.2f;
        Animate(0);
        Dirty=true;
        return;
    }
    const float T=SeedTime;
    const float Beat=SeedBeat(T);
    const float Morph=FMath::SmoothStep(4.05f,4.72f,T);
    FVector Center=Data->Feet*100+FVector(0,0,158+6*FMath::Sin(3*T)-49*Morph);
    FMinimalViewInfo View;SeedCamera(View);
    SeedHeart->SetWorldLocationAndRotation(Center,FRotator(View.Rotation.Pitch*.65,View.Rotation.Yaw,0));
    SeedHeart->SetWorldScale3D(FVector(FMath::Max(.001f,(1-Morph)*(.93f+.19f*Beat))));
    SeedHeart->SetVisibility(Morph<1);
    MineLight->SetWorldLocation(Center+FVector(0,0,63));
    MineLight->SetIntensity((1-Morph)*(1100+1250*Beat));
    MineLight->SetVisibility(Morph<1);
    if(T>=LandTime)RevealLand();
    if(SeedGround && (T==0 || T>.75f)){
        for(int I=0;I<SeedBlocks.Num();I++){
            const auto& B=SeedBlocks[I];
            float A=FMath::SmoothStep(B.Start,B.Start+.74f,T);
            FVector AtTime=B.Center+B.Offset*(1-A);
            for(int J=I*24;J<(I+1)*24;J++)
                SeedPose[J]=AtTime+(SeedVertices[J]-B.Center)*A;
        }
        SeedGround->UpdateMeshSection(0,SeedPose,{}, {}, {}, {});
    }
    if(T>4.36f){
        Explorer->SetVisibility(T<7.46f,true);
        Explorer->SetWorldScale3D(FVector(FMath::SmoothStep(4.36f,4.93f,T)));
        PoseWalker(0,T*3,.06f,0);
    }
}

void AValePawn::SeedCamera(FMinimalViewInfo& Out) const
{
    const float T=SeedTime;
    float Wide=FMath::SmoothStep(.65f,3.7f,T);
    float OrbitProgress=FMath::SmoothStep(4.78f,7.35f,T);
    float Enter=FMath::SmoothStep(6.75f,BirthEnd,T);
    float Yaw=Data->Look.Yaw+11*Wide+169*OrbitProgress;
    FVector Eye=Data->Feet*100+FVector(0,0,161);
    FVector FocusPoint=Eye-FVector(0,0,66*FMath::SmoothStep(1.f,4.8f,T));
    FVector Radial=FRotator(0,Yaw,0).Vector();
    float Settle=FMath::SmoothStep(3.95f,5.45f,T);
    FVector Arm=Radial*(330+314*Wide-244*Settle)+FVector(0,0,22+582*Wide-472*Settle);
    // Shorten the orbit before it can enter a trunk or hillside.
    if(T>=LandTime){
        for(int J=1;J<=48;J++){
            auto P=SeedCell((FocusPoint+Arm*(J/48.))/100);
            if(At(P)!=Vale::Air && At(P)!=Vale::Water){Arm*=FMath::Max(0.,(J-2)/48.);break;}
        }
    }
    Out.Location=FMath::Lerp(FocusPoint+Arm,Eye,double(Enter));
    FRotator View=(-Arm).Rotation();
    Out.Rotation=FQuat::Slerp(View.Quaternion(),Data->Look.Quaternion(),Enter).Rotator();
    Out.FOV=FMath::Lerp(57.f+10*Wide,91.f,Enter);
}
