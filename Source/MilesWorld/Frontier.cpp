#include "Vale.h"
#include "Async/ParallelFor.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AValePawn::Wilderness()
{
    using namespace Vale;
    // Keep the original valley's random stream and cell positions exactly intact.
    FRandomStream R(71051+WorldSeed);
    double SX=WorldSeed?R.FRandRange(-3000,3000):0;
    double SY=WorldSeed?R.FRandRange(-3000,3000):0;
    // Heights are independent. Keep ore and tree draws in the original order for saved seeds.
    TArray<FIntPoint> Columns;
    Columns.SetNumZeroed(Size*Size);
    ParallelFor(Size,[&](int Row){
    int Y=Row-Origin;
    for(int X=-Origin;X<Limit;X++)
    {
        int Dist=FMath::Max(FMath::Max(-X,X-Starter+1),FMath::Max(-Y,Y-Starter+1));
        if(!WorldSeed && Dist<=0)continue;
        auto Noise=[=](double S){return FMath::PerlinNoise2D({(X+SX)*S+11.3,(Y+SY)*S+3.85});};
        double Climate=Noise(.0043);
        double River=FMath::Abs(FMath::PerlinNoise2D({(X+SX)*.008+4.7,(Y+SY)*.008+2.1}));
        double Upland=FMath::SmoothStep(-.07,.36,Climate);
        double H=19+Noise(.032)*6+Noise(.088)*2.4+Upland*(15+Noise(.019)*19);
        H=FMath::Lerp(10.+Noise(.09),H,FMath::SmoothStep(.017,.103,River));
        if(WorldSeed)
        {
            H=FMath::Lerp(FMath::Max(17.,FMath::RoundToDouble(H)),H,FMath::SmoothStep(3.,10.,FVector2D(X-37,Y-64).Size()));
        }
        else if(Dist<=20)
        {
            int A=FMath::Clamp(X,0,Starter-1),B=FMath::Clamp(Y,0,Starter-1),Z=Height-1;
            while(Z>0 && !At({A,B,Z}))--Z;
            H=FMath::Lerp(double(Z),H,FMath::SmoothStep(0.,20.,double(Dist)));
        }
        int Top=FMath::Clamp(FMath::RoundToInt32(H),5,46);
        uint8 GroundFace=Top<=15?Sand:Top>34?Snow:Top>30?Granite:Climate<-.25?Clay:Meadow;
        Columns[Index(X,Y,0)]={Top,GroundFace};
    }
    });
    for(int Y=-Origin;Y<Limit;Y++)for(int X=-Origin;X<Limit;X++)
    {
        FIntPoint Column=Columns[Index(X,Y,0)];
        int Top=Column.X,GroundFace=Column.Y;
        if(!Top)continue;
        for(int Z=0;Z<=FMath::Max(Top,Sea);Z++)
        {
            int Ore=R.RandRange(0,99);
            Cells[Index(X,Y,Z)]=Z>Top?Water:Z==Top?GroundFace:Z>=Top-3?(GroundFace==Sand?Sand:Loam):Ore<2?Ruby:Ore<6?Copper:Granite;
        }
    }
    for(int Y=3-Origin;Y<Limit-3;Y++)for(int X=3-Origin;X<Limit-3;X++)
    {
        if((!WorldSeed && X>=-3 && X<Starter+3 && Y>=-3 && Y<Starter+3)||R.FRand()>.029f)continue;
        if(WorldSeed && FMath::Abs(X-37)<6 && FMath::Abs(Y-64)<6)continue;
        int Z=Height-1;
        while(Z>0 && !At({X,Y,Z}))Z--;
        uint8 Floor=At({X,Y,Z});
        if(Z+9>=Height || (Floor!=Meadow && Floor!=Snow) || (Floor==Snow && At({X,Y,Z-1})!=Loam))continue;
        bool Clear=true;
        for(int I=-3;I<=3;I++)for(int J=-3;J<=3;J++)
            if(At({X+I,Y+J,Z+3}))Clear=false;
        if(!Clear)continue;
        int H=R.RandRange(5,9);
        bool Golden=Floor!=Snow && FMath::PerlinNoise2D({(X+SX)*.018,(Y+SY)*.018})>.03;
        Trees.Add(FIntPoint(X,Y),FIntPoint(Z+1,H-1));
        for(int K=3;K<=H;K++)
        {
            int Radius=K==H?0:Golden?2:K%2==0?1:2;
            for(int I=-Radius;I<=Radius;I++)for(int J=-Radius;J<=Radius;J++)
            {
                if(Radius==2 && FMath::Abs(I)+FMath::Abs(J)==4)continue;
                Cells[Index(X+I,Y+J,Z+K)]=(Floor==Snow && K>=H-1)?Snow:Golden?Honey:Needles;
            }
        }
        for(int K=1;K<H-1;K++)Cells[Index(X,Y,Z+K)]=Golden?Birch:Cedar;
    }
}

void AValePawn::Stream(bool Immediate)
{
    using namespace Vale;
    constexpr int Full=5, Far=12;
    FIntPoint Center(int(Data->Feet.X+Origin)/Chunk,int(Data->Feet.Y+Origin)/Chunk);
    auto Ring=[Center](int Key){return FMath::Max(FMath::Abs(Key%Across-Center.X),FMath::Abs(Key/Across-Center.Y));};
    auto Tier=[Ring](int Key){
        int Distance=Ring(Key);
        return Distance<=Full?2:Distance<=Far?1:0;
    };
    if(Center!=LastCell)
    {
        Immediate|=FMath::Abs(LastCell.X-Center.X)>1 || FMath::Abs(LastCell.Y-Center.Y)>1;
        LastCell=Center;
        Work.Reset();
        for(int I=0;I<Chunks.Num();I++)
        {
            int Desired=Tier(I);
            if(Detail[I]==Desired)continue;
            if(!Desired)
            {
                Chunks[I]->DestroyComponent();
                Chunks[I]=nullptr;
                Detail[I]=0;
            }
            else Work.Add(I);
        }
        Work.Sort([Ring](int A,int B){return Ring(A)>Ring(B);});
    }
    // Spread geometry swaps over frames. The full-resolution cell array is
    // always authoritative for collision, edits, animals, and ray traversal.
    double Until=FPlatformTime::Seconds()+.002;
    while(!Work.IsEmpty())
    {
        int I=Work.Pop();
        if(!Chunks[I])
        {
            auto* C=NewObject<UProceduralMeshComponent>(this);
            C->ComponentTags.Add(TEXT("Terrain"));
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->RegisterComponent();
            Chunks[I]=C;
        }
        Detail[I]=Tier(I);
        Chunks[I]->SetCastShadow(Detail[I]==2);
        if(Detail[I]==2)Rebuild(I%Across,I/Across);
        else Horizon(I%Across,I/Across);
        if((!Immediate || Work.IsEmpty() || Ring(Work.Last())>2) && FPlatformTime::Seconds()>=Until)break;
    }
}

void AValePawn::Horizon(int CX,int CY)
{
    using namespace Vale;
    Mesh Far;
    // Distant patches use four-block-wide stepped columns with solid skirts.
    for(int Y=CY*Chunk-Origin;Y<(CY+1)*Chunk-Origin;Y+=4)
    for(int X=CX*Chunk-Origin;X<(CX+1)*Chunk-Origin;X+=4)
    {
        int Z=Height-1;
        while(Z>0 && !At({X+2,Y+2,Z}))--Z;
        int First=Z;
        uint8 Leaves=At({X+2,Y+2,Z});
        while(Z>0)
        {
            auto B=At({X+2,Y+2,Z});
            if(B && B!=Cedar && B!=Birch && B!=Needles && B!=Honey &&
                !(B==Snow && At({X+2,Y+2,Z-1})==Snow && At({X+2,Y+2,Z-2})==Needles))break;
            Z--;
        }
        int Top=At({X+2,Y+2,Z});
        FVector GroundFace(X*100+200,Y*100+200,100*(Z+1)-(Top==Water?12:0));
        FColor Haze(199,217,232,26);
        Far.Face(GroundFace-FVector(0,0,50),FVector(200,200,50),4,Tile(Top,1),Haze);
        for(int Side=0;Side<4;Side++)
        {
            int NX=X+2+(Side==0?4:Side==1?-4:0),NY=Y+2+(Side==2?4:Side==3?-4:0);
            int BaseZ=Z;
            bool Border=NX<CX*Chunk-Origin || NX>=(CX+1)*Chunk-Origin || NY<CY*Chunk-Origin || NY>=(CY+1)*Chunk-Origin;
            if(Border)BaseZ=FMath::Max(-1,Z-12);
            else while(BaseZ>=0 && !At({NX,NY,BaseZ}))--BaseZ;
            for(int K=Z;K>BaseZ;K-=3)
                Far.Face(GroundFace-FVector(0,0,100*(Z-K)+150),FVector(200,200,150),Side,K==Z?Tile(Top,0):Granite,Haze);
        }
        if(First-Z>=3)
        {
            int Crown=Leaves==Honey?Honey:Needles;
            for(int I=0;I<5;I++)
            {
                Far.Face(GroundFace+FVector(0,0,150),FVector(55,55,150),I,Cedar,Haze);
                Far.Face(GroundFace+FVector(0,0,(First-Z)*50+95),FVector(170,170,(First-Z)*50-95),I,Crown,Haze);
                Far.Face(GroundFace+FVector(0,0,(First-Z)*100+45),FVector(93,93,55),I,Crown,Haze);
            }
        }
    }
    auto* C=Chunks[CX+CY*Across].Get();
    C->ClearMeshSection(1);
    if(FortSight)C->ClearMeshSection(2);
    Far.Finish(C,0,Land);
}
