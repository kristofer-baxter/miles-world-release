#pragma once
#include "Vale.h"

namespace WildlifeDetail
{
inline bool ShouldDetail(const Vale::Critter& Beast,bool High,FVector Eye)
{
    if(!High || Beast.Pos.Z<0 || (Beast.Kind>9 && Beast.Kind!=18))return false;
    double Range=(Beast.Kind>=4 && Beast.Kind!=9?40.:23.)+(Beast.DetailedCoat?6.:0.);
    return FVector::DistSquared(Eye,Beast.Pos)<Range*Range;
}

// Split large primitives into a shell of small blocks. Vary only the
// exposed ends so adjacent cells stay joined without internal faces.
inline void Carve(Vale::Mesh& Mesh,int Kind,int Variant,int Section)
{
    Vale::Mesh Shell;
    const double Pitch=Kind==2?8.:Kind==9?9.:Kind==0?11.:Kind<4?16.:Kind==18?21.:26.;
    FRandomStream Grain(10007*Kind+Variant*31+Section);
    for(int V=0;V<Mesh.Vertices.Num();V+=24){
        FBox Bounds(ForceInit);
        for(int J=0;J<24;J++)Bounds+=Mesh.Vertices[V+J];
        FVector Size=Bounds.GetSize();
        FIntVector Count;
        for(int Axis=0;Axis<3;Axis++)Count[Axis]=FMath::Clamp(FMath::RoundToInt32(Size[Axis]/Pitch),1,7);
        FColor Base=Mesh.Colors[V];
        if(Count==FIntVector(1)){
            Shell.Box(Bounds.GetCenter(),Bounds.GetExtent(),Base);
            continue;
        }
        FVector Cell=Size/FVector(Count);
        for(int X=0;X<Count.X;X++)for(int Y=0;Y<Count.Y;Y++)for(int Z=0;Z<Count.Z;Z++){
            FIntVector P(X,Y,Z);
            FVector Lo=Bounds.Min+Cell*FVector(P),Hi=Lo+Cell;
            double Relief=FMath::Min(Pitch*.055,Cell.GetMin()*.09)*Grain.FRandRange(.1f,1.f);
            float Light=Grain.FRandRange(.80f,1.14f);
            auto Shade=[Light](uint8 C){return uint8(FMath::Min(255.f,C*Light+.5f));};
            FColor Dye(Shade(Base.R),Shade(Base.G),Shade(Base.B),Base.A);
            for(int Axis=0;Axis<3;Axis++){
                if(!P[Axis] && (Axis!=2 || Lo.Z>2))Lo[Axis]-=Relief;
                if(P[Axis]+1==Count[Axis])Hi[Axis]+=Relief;
            }
            // Small returns cover the height difference between neighboring tiles.
            for(int Side=0;Side<6;Side++){
                int Axis=Side/2;
                if((Side%2?P[Axis]==0:P[Axis]+1==Count[Axis])){
                    Shell.Face((Lo+Hi)*.5,(Hi-Lo)*.5,Side,Vale::White,Dye);
                    continue;
                }
                for(int Edge=0;Edge<3;Edge++)if(Edge!=Axis){
                    for(int Sign:{-1,1}){
                        FVector A=Lo,B=Hi;
                        if(Sign<0){if(Lo[Edge]>=Bounds.Min[Edge])continue;B[Edge]=Bounds.Min[Edge];}
                        else {if(Hi[Edge]<=Bounds.Max[Edge])continue;A[Edge]=Bounds.Max[Edge];}
                        Shell.Face((A+B)*.5,(B-A)*.5,Side,Vale::White,Dye);
                    }
                }
            }
        }
    }
    Mesh=MoveTemp(Shell);
}

template<typename F>
void Features(int Kind,F Box)
{
    constexpr uint32 Ivory=0xffefcc,Dark=0x22192c,Gold=0xffbb46;
    for(int D:{-1,1}){
        switch(Kind){
        case 0: // Mask, soft bib, haunches and a stepped brush
            Box(30,D*15,89,10,8,7,Dark);
            Box(36,D*15,83,3,5,7,0xffb2a3);
            Box(49,D*15,65,7,10,3,0xff942f);
            Box(49,D*18,56,5,8,5,0xffb552);
            Box(46,D*17,50,12,11,9,Ivory);
            Box(37,D*22,46,16,5,7,0xffdbaf);
            Box(31,D*22,49,10,6,7,Ivory);
            Box(54,D*11,45,16,5,2,0x7c3427);
            Box(26,D*13,34,21,14,19,0xffdda8);
            Box(17,D*17,31,9,7,13,Ivory);
            Box(-22,D*17,35,19,8,23,0xe95817);
            Box(-25,D*17,47,15,7,8,0xff8325);
            Box(-50,D*11,46,18,6,21,0xe94b12);
            Box(-63,D*11,52,14,7,19,0xff7920);
            Box(-74,D*11,56,11,6,17,Ivory);
            break;
        case 1:
            for(int J=0;J<5;J++)Box(-36+J*18,D*30,47+(J%2)*6,17,9,24,0xffe5bb);
            Box(49,D*29,60,25,14,11,0xa05c2e);
            Box(60,D*30,65,10,13,15,0x854126);
            Box(56,D*30,72,11,11,8,0xe6ad66);
            Box(74,D*12,71,2,3,3,Ivory);
            break;
        case 2:
            Box(13,D*8,77,7,6,6,0x926748);
            Box(-12,D*13,19,20,8,20,0xbc9c81);
            Box(26,D*6,35,8,9,6,Ivory);
            Box(30,D*10,45,2,2,2,Ivory);
            break;
        case 3:
            Box(47,D*44,190,7,23,7,0xf2b96a);
            Box(47,D*53,201,6,7,25,Ivory);
            Box(47,D*34,203,6,6,7,Ivory);
            Box(41,D*27,155,16,9,5,0xffad86);
            Box(74,D*21,146,4,3,3,Ivory);
            Box(60,D*13,126,32,11,10,0xffd197);
            Box(48,D*15,101,13,8,36,0xe99350);
            break;
        case 4:
            for(int J=0;J<6;J++){
                Box(46+10*J,D*21,170+33*J,18,10,23,0x217779);
                Box(35+10*J,D*9,181+33*J,12,12,12,0x86c94e);
            }
            Box(178,D*21,355,13,9,7,0x165156);
            break;
        case 5:
            for(int J=0;J<5;J++)Box(85,D*(J*12+5),185-J*4,10,12,22,0x3378cc);
            Box(99,D*31,149,36,18,14,0x334777);
            break;
        case 6:
            for(int J=0;J<4;J++)Box(-56+J*36,D*34,143,20,17,36,0xe39228);
            Box(149,D*20,77,8,8,6,0x42511e);
            break;
        case 7:
            Box(106,D*40,253,38,10,9,0xab3429);
            Box(116,D*44,240,4,5,10,Gold);
            Box(169,D*39,237,13,5,10,0x672120);
            Box(122,D*35,196,35,8,18,0xffaf5f);
            Box(151,D*32,187,42,9,10,0xffcc86);
            Box(85,D*47,107,22,17,14,0xb43723);
            for(int J=0;J<3;J++)Box(94,D*(41+J*6),98,11,5,11,Ivory);
            for(int J=0;J<4;J++)Box(-58+J*29,D*39,166,14,18,29,0xac3129);
            break;
        case 8:
            for(int J=0;J<5;J++)Box(-58+J*29,D*46,75,24,12,37+(J%2)*15,0x5b3527);
            Box(78,D*63,141,22,30,22,0x8c5140);
            Box(194,D*25,116,8,8,16,Ivory);
            break;
        case 9:
            for(int J=0;J<4;J++)Box(-14+J*7,D*22,22+J*2,6,6,21,0x9f6033);
            Box(25,D*11,55,4,17,17,Gold);
            Box(22,D*16,66,8,12,4,0x6d3625);
            break;
        }
    }
    if(Kind==0){
        Box(32,0,34,13,23,19,Ivory);
        Box(28,0,24,14,19,8,0xffdeab);
        Box(-56,0,61,25,18,7,0xff8522);
        Box(-78,0,67,13,16,6,Ivory);
        Box(57,0,42,13,21,5,0xffd6a1);
    }
    if(Kind==3)Box(54,0,110,10,22,34,Ivory);
}
}
