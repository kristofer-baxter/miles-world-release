#include "StrikeMotion.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

int AValePawn::SwingPower(int Weapon,int Beat) const
{
    if(Weapon==Vale::Blade)return (Own(Vale::Forge)?53:35)+(Beat==2?30:Beat==1?10:0);
    return Vale::HeavyDamage(Weapon);
}

void AValePawn::Lunge(int Id,FVector Direction,double Travel)
{
    Direction=Direction.GetSafeNormal2D();
    for(;Travel>0;Travel-=.08){
        FVector P=(Id<0?Data->Feet:Herd[Id].Pos)+Direction*FMath::Min(Travel,.08);
        // Require support under the centre, even when one heel is still on solid ground.
        int Below=At({FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),FMath::FloorToInt32(P.Z-.08)});
        if(!Below || Below==Vale::Water)break;
        if(Id<0){
            if(Overlap(P))break;
            Data->Feet=P;
        }else if(!Fit(Id,P,Direction.Rotation().Yaw,true))break;
    }
}

void AValePawn::TraceEdge(int Id,int Code,const FTransform& Tool,double Length,int Power,bool Close)
{
    if(!Code)return;
    Blows::Pose Stroke(Code);
    int Phase=(Code-1)%201-100;
    if(!Blows::Melee(Stroke.Gear) || Phase< -60 || Phase>32)return;
    const bool Spear=Stroke.Gear==Vale::Lance;
    FVector Tip=Tool.TransformPosition(FVector(0,0,Length));
    FVector Width=Spear?FVector(0,3,0):FVector(0,0,Stroke.Gear==Vale::Blade?Length*.24:5);
    auto& Path=Strokes.FindOrAdd(Id);
    double Now=GetWorld()->GetTimeSeconds();
    if(Path.Num()){
        const auto& Prev=Path.Last();
        if(Prev.Close!=Close || (Prev.Code-1)/201!=(Code-1)/201 || Prev.At+.14<Now ||
            FVector::DistSquared(Prev.Tip,Tip)>240*240)Path.Reset();
        else if(Prev.Tip.Equals(Tip,.12))return;
    }
    // A forged blade keeps the same yellow opener and red finisher.
    if(Stroke.Gear==Vale::Blade && Id<=0 && Own(Vale::Forge))Power-=18;
    // Keep a readable silhouette when a blade is almost edge-on to the camera.
    FVector Span=Tool.TransformVector(Width);
    if(Close && !Spear)Span=FMath::Lerp(Span,FVector(0,0,Stroke.Gear==Vale::Hammer?6.:8.),.65);
    Path.Add({Tip,Tip-Span,Now,Code,Power,Close});
}

void AValePawn::PaintStrokes(const FTransform& Frame)
{
    Vale::Mesh NearMesh,FarMesh;
    const double Now=GetWorld()->GetTimeSeconds();
    auto Heat=[](int Power){
        double HeatLevel=FMath::Clamp((Power-35.)/30.,0.,1.);
        return FColor(255,uint8(211-204*HeatLevel),3,148);
    };
    // Double-sided, tapered strips. Camera-space history keeps the local arc
    // glued to the view model during a fast turn or a forward step.
    auto Strip=[](Vale::Mesh& M,FVector A,FVector B,FVector C,FVector D,FColor Color){
        int I=M.Vertices.Num();
        FVector Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();
        for(auto Point:{A,B,C,D}){
            M.Vertices.Add(Point);M.Normals.Add(Normal);M.Colors.Add(Color);
            M.UV.Add({(Vale::White%8+.5)/8.,(Vale::White/8+.5)/8.});
        }
        M.Triangles.Append({I,I+1,I+2,I,I+2,I+3,I+2,I+1,I,I+3,I+2,I});
    };
    for(auto It=Strokes.CreateIterator();It;++It){
        auto& Path=It.Value();
        Path.RemoveAll([Now](const FEdgeSample& S){return Now-S.At>.145;});
        if(Path.IsEmpty() || (It.Key()==0 && (Path.Last().Close==Third || !Equipped || ChainGear!=Gear))){
            It.RemoveCurrent();continue;
        }
        if(It.Key()==MIN_int32){
            for(const auto& Segment:Path){
                FVector U,V;
                (Segment.Tip-Segment.Base).GetSafeNormal().FindBestAxisVectors(U,V);
                double Width=1.7*(1-(Now-Segment.At)/.145);
                for(auto Edge:{U,V})Strip(FarMesh,Segment.Base-Edge*Width,Segment.Tip-Edge*Width,
                    Segment.Tip+Edge*Width,Segment.Base+Edge*Width,Heat(Segment.Power));
            }
            continue;
        }
        auto Inner=[Now](const FEdgeSample& S){return FMath::Lerp(S.Base,S.Tip,(Now-S.At)/.145);};
        for(int J=1;J<Path.Num();J++){
            auto& A=Path[J-1];auto& B=Path[J];
            auto& M=B.Close?NearMesh:FarMesh;
            if((B.Code-1)/603==Vale::Lance){
                // Twin wakes flare away from the shaft, visible even looking down its axis.
                for(double Side:{-1.,1.}){
                    FVector P=A.Tip+(A.Tip-A.Base)*Side*3;
                    FVector Q=B.Tip+(B.Tip-B.Base)*Side*3;
                    Strip(M,P,Q,Q+(Inner(B)-B.Tip)*Side,P+(Inner(A)-A.Tip)*Side,Heat(B.Power));
                    if(B.Close && J==Path.Num()-1){
                        double Fade=1-(Now-B.At)/.145;
                        FVector Back=Q+FVector(-39,Side*9,-6)*Fade;
                        FVector Lip(0,Side*1.9*Fade,1.5*Fade);
                        Strip(M,Back,Q,Q+Lip,Back+Lip*.05,Heat(B.Power));
                    }
                }
            }else Strip(M,A.Tip,B.Tip,Inner(B),Inner(A),Heat(B.Power));
        }
    }
    StaffRays.RemoveAll([Now](const StaffRay& Ray){return Now-Ray.Born>.19;});
    for(const auto& Ray:StaffRays){
        FVector Start=Ray.Start*100+FVector(0,0,-18),End=Ray.End*100;
        if(Ray.Local && Equipped && Gear==Vale::Staff){
            Start=Held->GetComponentTransform().TransformPosition(FVector(0,0,37));
            if(!Third)Start=Frame.GetLocation()+(Start-Frame.GetLocation())*.64;
        }
        FVector Axis=(End-Start).GetSafeNormal();
        if(Axis.IsNearlyZero())continue;
        FVector U,V;Axis.FindBestAxisVectors(U,V);
        double Fade=FMath::Clamp(1.-(Now-Ray.Born)/.19,0.,1.);
        FVector Side=FVector::CrossProduct(Axis,Frame.GetLocation()-Start).GetSafeNormal();
        if(Side.IsNearlyZero())Side=U;
        auto Band=[&](double Lo,double Hi,FColor Tint){
            FVector Left=Side*(Lo*Fade),Right=Side*(Hi*Fade);
            Strip(FarMesh,Start+Left,Start+Right,End+Right,End+Left,Tint);
        };
        Band(-1.1,1.1,FColor(249,129,255,255));
        for(double Sign:{-1.,1.}){
            Band(Sign*1.1,Sign*3.6,FColor(162,5,255,255));
            Band(Sign*3.6,Sign*4.4,FColor(84,3,255,255));
        }
        for(int J=0;J<8;J++){
            double Angle=J*PI*.25;
            FVector Outward=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
            FarMesh.Box(End-Axis*5+Outward*(7+27*(1-Fade)),FVector(2.6*Fade),FColor(219,47,255,255));
        }
    }
    auto Submit=[&](Vale::Mesh& M,TObjectPtr<UProceduralMeshComponent>& Part,bool Close){
        if(!M.Vertices.Num()){if(Part)Part->SetVisibility(false);return;}
        if(!Part){
            Part=NewObject<UProceduralMeshComponent>(this);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCastShadow(false);
            if(Close)Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
            Part->RegisterComponent();
        }
        if(Close)Part->SetWorldTransform(Frame);
        Part->SetVisibility(true);
        M.Finish(Part,0,Land);
    };
    Submit(NearMesh,NearRibbon,true);
    Submit(FarMesh,FarRibbon,false);
}
