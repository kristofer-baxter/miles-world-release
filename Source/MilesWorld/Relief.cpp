#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// Small, cosmetic blocks are batched by chunk. They never enlarge the
// placement grid or enter the world's material and collision maps.
void AValePawn::DetailTick()
{
    using namespace Vale;
    FIntPoint Center(int(Data->Feet.X+Origin)/Chunk,int(Data->Feet.Y+Origin)/Chunk);
    if(!Rich)Center=FIntPoint(-100,-100);
    if(Center!=DetailOrigin){
        for(int Y=DetailOrigin.Y-1;Y<=DetailOrigin.Y+1;Y++)for(int X=DetailOrigin.X-1;X<=DetailOrigin.X+1;X++){
            if(X<0||Y<0||X>=Across||Y>=Across || (FMath::Abs(X-Center.X)<=1 && FMath::Abs(Y-Center.Y)<=1))continue;
            int Id=X+Across*Y;
            if(Relief[Id]){Relief[Id]->DestroyComponent();Relief[Id]=nullptr;}
        }
        DetailOrigin=Center;
        for(int Y=Center.Y-1;Y<=Center.Y+1;Y++)for(int X=Center.X-1;X<=Center.X+1;X++){
            if(X<0||Y<0||X>=Across||Y>=Across)continue;
            int Id=X+Across*Y;
            if(!Relief[Id])ReliefQueue.AddUnique(Id);
        }
    }
    if(!ReliefQueue.Num())return;
    int Id=ReliefQueue[0];ReliefQueue.RemoveAt(0);
    if(FMath::Abs(Id%Across-Center.X)>1 || FMath::Abs(Id/Across-Center.Y)>1)return;
    if(Detail[Id]!=2){ReliefQueue.AddUnique(Id);return;}
    DetailMesh(Id);
}

void AValePawn::DetailMesh(int Id)
{
    using namespace Vale;
    if(!Relief[Id]){
        auto* Part=NewObject<UProceduralMeshComponent>(this);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->RegisterComponent();Relief[Id]=Part;
    }
    int X0=Id%Across*Chunk-Origin,Y0=Id/Across*Chunk-Origin;
    Mesh M;
    const FIntVector Sides[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1}};
    for(int Z=Depths.FindRef(Id);Z<Height;Z++)
    for(int Y=Y0;Y<Y0+Chunk;Y++)for(int X=X0;X<X0+Chunk;X++){
        FIntVector P(X,Y,Z);
        int B=At(P);
        if(B==Water && At(P+FIntVector(0,0,1))==Air){
            uint32 Hsh=uint32(Index(X,Y,Z))*2246822519u ^ uint32(WorldSeed);
            FVector Top=FVector(P)*100+FVector(50,50,WaterTop(P)*100);
            if(WaterLevel(P)==8 || (X==60 && (Y==61||Y==62) && !WorldSeed)){
                for(int J=0;J<6;J++)M.Box(Top+FVector(-40+J*15,int((Hsh>>(J*4))%88)-44,3),FVector(11,9,5+J%3*5),FColor(155,250,255,80));
            }else if(Hsh%43==0 && WaterLevel(P)==9 && !Data->Changes.Contains(Index(X,Y,Z))){
                M.Box(Top,FVector(25,19,2),FColor(22,108,23,15));
                for(int D:{-1,1}){
                    M.Box(Top+FVector(D*9,0,7),FVector(5,6,6),FColor(255,56,104,42));
                    M.Box(Top+FVector(0,D*8,6),FVector(6,5,5),FColor(255,99,143,55));
                }
                M.Box(Top+FVector(0,0,11),FVector(5),FColor(255,198,25,79));
            }
        }
        if(!B || B>=Bed || B==Water || InFlight(P) || (FortSight && FortPieces.Contains(P)))continue;
        bool Rock=B==Granite||B==Moss||B==Slate||B==Copper||B==Ruby||B==Coal;
        bool Leaf=B==Honey||B==Needles;
        if(!Rock && !Leaf && B!=Meadow && B!=Cedar && B!=Boards && B!=Lantern && B!=Birch && B!=Brick && B!=Sand && B!=Snow)continue;
        FVector Center=FVector(P)*100+FVector(50);
        for(int I=0;I<5;I++){
            if(At(P+Sides[I]))continue;
            uint32 Seed=uint32(Index(X,Y,Z))*2654435761u+I*839273u+uint32(WorldSeed)*10973u;
            Seed=(Seed^(Seed>>16))*2246822519u;
            FVector N(Sides[I]),U=I<2?FVector::RightVector:FVector::ForwardVector,V=I==4?FVector::RightVector:FVector::UpVector;
            auto Piece=[&](double A,double H,double W,double L,double Depth,FColor C){
                FVector Point=Center+N*(49.8+Depth*.5)+U*A+V*H;
                FVector Half=(N.GetAbs()*Depth+U*W+V*L)*.5;
                for(int Face=0;Face<6;Face++)if(Face!=(I^1))M.Face(Point,Half,Face,White,C);
            };
            double A=int(Seed%6)*12-30,H=int((Seed>>4)%6)*12-30;
            if(I==4 && (B==Meadow || B==Sand) && !Data->Changes.Contains(Index(X,Y,Z))){
                bool Edge=false;
                for(int D=0;D<4;D++)Edge|=At(P+Sides[D])==Water || At(P+Sides[D]-Sides[4])==Water;
                if(Edge && Seed%3!=1){
                    for(int J=-1;J<=1;J++){
                        double Stem=23+((Seed>>((J+1)*4))%40);
                        Piece(14*J,H,5,5,Stem,FColor(55,128,26,15));
                        M.Box(Center+FVector(14*J,H,52+Stem),FVector(4,4,7),FColor(146,69,14,17));
                    }
                }else if(B==Meadow && Seed%4==0){
                    FColor Petals=Seed%7<3?FColor(255,24,26,36):Seed%7<5?FColor(255,162,4,42):FColor(255,103,171,45);
                    for(int J=-1;J<=1;J++){
                        double Tall=20+((Seed>>((J+1)*7))%23);
                        FVector Bloom=Center+FVector(J*26,H*J,50+Tall);
                        Piece(J*26,H*J,5,5,Tall,FColor(29,124,9,21));
                        M.Box(Bloom,FVector(11,6,5),Petals);
                        M.Box(Bloom,FVector(6,11,5),Petals);
                        M.Box(Bloom+FVector(0,0,6),FVector(4,4,3),FColor(255,218,29,80));
                    }
                }else if(B==Meadow && Seed%17==0){
                    for(int J=0;J<3;J++){
                        double Offset=J*17-17;
                        double Tall=12+((Seed>>(J*6))%17);
                        Piece(Offset,H,6,6,Tall,FColor(214,192,145,19));
                        M.Box(Center+FVector(Offset,H,50+Tall),FVector(9,9,5),J==1?FColor(237,40,10,18):FColor(183,68,21,16));
                        M.Box(Center+FVector(Offset+2,H,56+Tall),FVector(3,4,2),FColor(255,213,129,15));
                    }
                }else if(B==Meadow && Seed%11==2){
                    for(int J=-2;J<=2;J++)Piece(14*J,4*J,11,13,38-FMath::Abs(J)*10,FColor(21,102+14*J,27,18));
                    M.Box(Center+FVector(12,0,79),FVector(6),FColor(230,20,31,26));
                }
            }
            if(B==Lantern){
                for(int D:{-1,1}){
                    Piece(D*44,0,12,100,5,FColor(72,30,8,15));
                    Piece(0,D*44,76,12,5,FColor(116,51,8,18));
                    Piece(0,D*27,45,6,4,FColor(248,121,10,64));
                }
                Piece(0,0,34,34,4,FColor(255,229,125,255));
            }else if(Leaf){
                if(Seed%3==0){
                    Piece(A,H,35,29,24,B==Honey?FColor(244,139,8,19):FColor(26,101,14,18));
                    Piece(A+6,H+7,16,15,36,B==Honey?FColor(255,183,27,20):FColor(72,142,13,24));
                    continue;
                }
                Piece(A,H,24,24,9,B==Honey?FColor(231,115,6,18):FColor(14,80,28,18));
                Piece(-A,-H,13,13,12,B==Honey?FColor(255,175,19,22):FColor(41,123,33,19));
            }else if(B==Meadow && I<4){
                for(int J=0;J<4;J++){
                    double Length=9+((Seed>>(J*4))%4)*5;
                    Piece(-37.5+25*J,50-Length*.5,25,Length,4+J%3,FColor(41+J*7,100+J*8,12,16));
                }
                Piece(A,5,11,10,4,FColor(57,107,23,15));
            }else if(B==Meadow){
                if(Seed%3)continue;
                Piece(A,H,19,14,3,FColor(81,145,17,12));
                Piece(A+9,H-11,9,8,5,FColor(118,161,31,16));
            }else if(Rock || B==Sand || B==Snow){
                if(Seed%3==0)continue;
                int Light=B==Coal?14:B==Slate?37:60+(Seed%19);
                FColor C=B==Snow?FColor(184,215,246,20):B==Sand?FColor(196,146,63,15):B==Moss?FColor(51,87,24,19):FColor(Light,Light+4,Light+9,16);
                Piece(A,H,23,14,4,C);
                if(B==Copper||B==Ruby)C=B==Ruby?FColor(238,14,52,86):FColor(213,86,36,47);
                Piece(-A,-H,12,12,6,C);
            }else if(I<4 && (B==Cedar || B==Birch)){
                Piece(A,0,10,99,4,B==Cedar?FColor(46,16,7,13):FColor(142,129,94,18));
                Piece(-A,H,16,9,6,FColor(38,19,10,12));
            }else if(B==Boards || B==Brick){
                Piece(A,H,29,13,3,B==Brick?FColor(141,39,17,13):FColor(147,73,23,14));
            }
        }
    }
    M.Finish(Relief[Id],0,Land);
}
