#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Camera/CameraComponent.h"

namespace Vale
{
static const FIntVector Directions[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static const FIntVector Right[]={{0,1,0},{0,-1,0},{-1,0,0},{1,0,0},{1,0,0},{1,0,0}};
static const FIntVector Up[]={{0,0,1},{0,0,1},{0,0,1},{0,0,1},{0,1,0},{0,-1,0}};

void Mesh::Face(FVector Center,FVector Half,int Side,int Texture,FColor Tint,const float* AO)
{
    int Base=Vertices.Num();
    FVector N(Directions[Side]),U(Right[Side]),V(Up[Side]);
    for(int I=0;I<4;I++)
    {
        bool R=I==1 || I==2, T=I>=2;
        Vertices.Add(Center+(N+(R?U:-U)+(T?V:-V))*Half);
        Normals.Add(N);
        UV.Add({(Texture%8+(R?.999:.001))/8.,(Texture/8+(T?.001:.999))/8.});
        float Shade=AO?AO[I]:1.f;
        Colors.Emplace(uint8(Tint.R*Shade),uint8(Tint.G*Shade),uint8(Tint.B*Shade),Tint.A);
    }
    Triangles.Append({Base,Base+2,Base+1,Base,Base+3,Base+2});
}

void Mesh::Box(FVector Center,FVector Half,FColor Tint)
{
    for(int I=0;I<6;I++) Face(Center,Half,I,White,Tint);
}

void Mesh::Finish(UProceduralMeshComponent* Component,int Slot,UMaterialInterface* Material)
{
    if(!Vertices.Num()){ Component->ClearMeshSection(Slot); return; }
    TArray<FProcMeshTangent> Tangents;
    if(Vertices.Num()>0 && Component->ComponentHasTag(TEXT("Terrain")))
    {
        Tangents.Reserve(Vertices.Num());
        for(int J=0;J<Vertices.Num();J+=4)
        {
            FVector T=(Vertices[J+1]-Vertices[J]).GetSafeNormal();
            for(int I=0;I<4;I++)Tangents.Emplace(T,true);
        }
    }
    Component->CreateMeshSection(Slot,Vertices,Triangles,Normals,UV,Colors,Tangents,false);
    Component->SetMaterial(Slot,Material);
}
}



uint8 AValePawn::At(FIntVector P) const
{
    using namespace Vale;
    if(!In(P))return Air;
    int Key=Index(P.X,P.Y,P.Z);
    if(P.Z>=0)return Cells[Key];
    if(Currents.Contains(Key))return Water;
    if(const uint8* Edited=Data->Changes.Find(Key))return *Edited;
    // Below the original map, generate rock only where it is queried.
    uint32 H=uint32(Key)*2654435761u+uint32(WorldSeed)*2246822519u;
    H=(H^(H>>16))*2246822519u; H^=H>>13;
    if(P.Z<=-240 || (P.Z<-90 && H%17==0))return Coal;
    return P.Z<-28 && H%41==0?Ruby:H%19==0?Copper:P.Z<-80?Slate:Granite;
}

void AValePawn::NoteDepth(int Key)
{
    using namespace Vale;
    int Z=Key/(Size*Size)-(Key%(Size*Size)!=0);
    int XY=Key-Z*Size*Size;
    int X=XY%Size,Y=XY/Size;
    for(int A=(X-1)/Chunk;A<=FMath::Min(Across-1,(X+1)/Chunk);A++)
    for(int B=(Y-1)/Chunk;B<=FMath::Min(Across-1,(Y+1)/Chunk);B++)
    {
        auto& Floor=Depths.FindOrAdd(A+B*Across);
        Floor=FMath::Min(Floor,FMath::Max(Bottom,Z-1));
    }
}

void AValePawn::Terrain()
{
    using namespace Vale;
    Cells.SetNumZeroed(Size*Size*Height);
    if(!WorldSeed)
    {
    FRandomStream Rand(91137);
    TArray<int32> Tops;
    Tops.SetNum(Starter*Starter);
    for(int Y=0;Y<Starter;Y++) for(int X=0;X<Starter;X++)
    {
        auto Noise=[=](double S){return FMath::PerlinNoise2D({X*S+11.3,Y*S+3.85});};
        double Dist=FVector2D(X-64,Y-64).Size();
        double Rim=FMath::Clamp((Dist-38)/25.,0.,1.);
        double River=FMath::Abs(X-58-7*FMath::Sin(Y*.104));
        double Cove=FVector2D((X-59)*.78,Y-63).Size();
        double Bank=FMath::Min(River+4.,Cove*.75);
        double Hills=19+Noise(.034)*7+Noise(.092)*2+Noise(.19)*.7;
        Hills+=Rim*(11+13*Noise(.054)+7*Noise(.022));
        double Ridge=FMath::Max(0.,1.-FVector2D(X-109,Y-47).Size()/21.);
        Hills+=Ridge*12;
        double H=FMath::Lerp(10.+Noise(.08)*2,Hills,FMath::SmoothStep(3.,13.,Bank));
        H=FMath::Lerp(19.,H,FMath::SmoothStep(3.,8.,FVector2D(X-37,Y-64).Size()));
        int Top=FMath::Clamp(FMath::RoundToInt(H),4,42);
        Tops[X+Starter*Y]=Top;
        for(int Z=0;Z<=FMath::Max(Sea,Top);Z++)
        {
            int Ore=Rand.RandRange(0,99);
            Cells[Index(X,Y,Z)]=Z>Top?Water:Z==Top?(Top>30?Snow:Top>26?Granite:Top<=Sea+1?Sand:Meadow):
                Z>Top-4?(Top<=Sea+1?Sand:Loam):Ore<2?Ruby:Ore<6?Copper:Granite;
        }
    }
    for(int Y=4;Y<Starter-4;Y++) for(int X=4;X<Starter-4;X++)
    {
        int Z=Tops[X+Y*Starter]+1;
        if(At({X,Y,Z-1})!=Meadow || Rand.FRand()>.034f || (X>=33 && X<57 && FMath::Abs(Y-64)<6))continue;
        bool Clear=true;
        for(int A=-3;A<=3;A++)for(int B=-3;B<=3;B++)
            if(At({X+A,Y+B,Z+2})!=Air) Clear=false;
        if(!Clear) continue;
        bool Autumn=Rand.FRand()<.36f;
        int High=Autumn?5:Rand.RandRange(6,9);
        Trees.Add(FIntPoint(X,Y),FIntPoint(Z,High));
        for(int K=2;K<=High;K++)
        {
            int Rad=Autumn?(K==High?1:2):K==High?0:FMath::Min((High-K+2)/2,K%2?1:2);
            for(int A=-Rad;A<=Rad;A++)for(int B=-Rad;B<=Rad;B++)
            {
                if(Rad && FMath::Abs(A)+FMath::Abs(B)==2*Rad && Rand.FRand()<.68f)continue;
                Cells[Index(X+A,Y+B,Z+K)]=Autumn?Honey:Needles;
            }
        }
        for(int K=0;K<High-1;K++) Cells[Index(X,Y,Z+K)]=Autumn?Birch:Cedar;
    }
    // A lantern lodge on the far shore. It uses ordinary editable blocks.
    auto Put=[&](int X,int Y,int Z,uint8 Type){Cells[Index(X,Y,Z)]=Type;};
    for(int X=62;X<=81;X++)for(int Y=46;Y<=62;Y++)
    {
        Trees.Remove(FIntPoint(X,Y));
        for(int Z=17;Z<42;Z++)Put(X,Y,Z,Air);
        if(X>=69)
        {
            for(int Z=9;Z<=15;Z++)Put(X,Y,Z,Loam);
            Put(X,Y,16,Meadow);
        }
    }
    for(int X=60;X<=78;X++)for(int Y=50;Y<=60;Y++)
    {
        if(X<67 && FMath::Abs(Y-55)>1)continue;
        Trees.Remove(FIntPoint(X,Y));
        Put(X,Y,16,Boards);
        if((X==60||X==64) && Y!=55)
        {
            for(int Z=9;Z<=17;Z++)Put(X,Y,Z,Cedar);
            Put(X,Y,18,Lantern);
        }
        if(X==67 && (Y==50||Y==60))
            for(int Z=10;Z<=20;Z++)Put(X,Y,Z,Cedar);
    }
    for(int X=69;X<=77;X++)for(int Y=51;Y<=59;Y++)
    {
        int R=FMath::Abs(Y-55);
        if(X!=69 && X!=77 && R<4)continue;
        for(int Z=17;Z<=24-R;Z++)
        {
            if(X==69 && R==0 && Z<20)continue;
            bool Window=(Z==18||Z==19) && (R==2 || (R==4 && X>=72 && X<=74));
            Put(X,Y,Z,Window?Air:((X==69||X==77)&&R==4)?Cedar:Z==20?Cedar:Boards);
        }
    }
    for(int X=66;X<=78;X++)for(int Y=50;Y<=60;Y++)
    {
        int Z=25-FMath::Abs(Y-55);
        Put(X,Y,Z,(X==66||X==78)?Cedar:Brick);
        Put(X,Y,Z+1,Y==55?Gold:Brick);
    }
    for(int Z=21;Z<=26;Z++)Put(75,58,Z,Slate);
    for(int Y:{52,58})Put(68,Y,19,Lantern);
    Put(68,55,22,Lantern);
    // Projecting timber trusses, lit gables, roof crest and a planted porch.
    for(int D:{-1,1}){
        for(int J=0;J<5;J++){
            Put(65,55+D*(J+1),25-J,Cedar);
            Put(65,55+D*(J+1),26-J,Coral);
            Put(68,55+D*(J+1),24-J,Gold);
        }
        for(int Z=17;Z<=21;Z++)Put(66,55+D*4,Z,Cedar);
        for(int Y=2;Y<=4;Y++){Put(66,55+D*Y,17,Moss);Put(66,55+D*Y,18,Needles);}
        Put(66,55+D*4,19,Lantern);
        Put(68,55+D,21,Lantern);
        Put(68,55+D,22,Lantern);
        for(int X=67;X<=78;X+=2)Put(X,55+D*5,21,Coral);
    }
    Put(65,55,26,Cedar);Put(65,55,27,Gold);Put(65,55,25,Lantern);
    // A spring spills over a mossy outcrop beside the pier.
    for(int X=61;X<=69;X++)for(int Y=59;Y<=64;Y++){
        int Edge=FMath::Abs(Y-61);
        int H=FMath::Min(21,15+(X-61)*2)-Edge/2;
        Trees.Remove({X,Y});
        for(int Z=10;Z<=H;Z++)Put(X,Y,Z,Z==H?Meadow:(Z+X+Y)%3?Granite:Moss);
        if(Edge<1 || (Y==62 && X<66)){
            int Base=X==61?15:15+(X-62)*2;
            for(int Z=Base;Z<=H;Z++){
                Put(X,Y,Z,Water);
                if(Z<H || X==61)Currents.Add(Index(X,Y,Z),8);
            }
        }
    }
    // Grade a walking path from the start to a short pier.
    for(int X=40;X<=54;X++) for(int Y=63;Y<=65;Y++)
    {
        int Z=FMath::Max(15,19-(X-40)/2);
        for(int K=Z+1;K<35;K++)Put(X,Y,K,Air);
        if(X<49)for(int K=10;K<Z;K++)Put(X,Y,K,Loam);
        Put(X,Y,Z,X>=47?Boards:Sand);
        if((X==49||X==54) && Y!=64)
        {
            for(int K=10;K<=16;K++)Put(X,Y,K,Cedar);
            Put(X,Y,17,Lantern);
        }
    }
    Home.Z=Tops[37+64*Starter]+1.001;
    }
    Wilderness();
    Forest();
    if(WorldSeed)
    {
        Home.Z=Height;
        while(Home.Z>1 && !At({37,64,int(Home.Z)-1}))Home.Z--;
        Home.Z+=.001;
    }
    Settle();
    Chambers();
    for(auto& Pair:Data->Changes)
    {
        if(Cells.IsValidIndex(Pair.Key) && Pair.Value<Count){
            Currents.Remove(Pair.Key);Cells[Pair.Key]=Pair.Value;
        }
        if(Pair.Key>=Bottom*Size*Size && Pair.Key<Size*Size)NoteDepth(Pair.Key);
    }
    // Extend legacy one-cell beds only where the second space is clear.
    TArray<int> FeetToAdd;
    for(const auto& Pair:Data->Changes)if(Pair.Value==Bed){
        int XY=(Pair.Key%(Size*Size)+Size*Size)%(Size*Size);
        FIntVector P(XY%Size-Origin+1,XY/Size-Origin,(Pair.Key-XY)/(Size*Size));
        if(In(P) && At(P)==Air && FVector::Dist(Data->Feet,FVector(P)+FVector(.5))>2)FeetToAdd.Add(Pair.Key+1);
    }
    for(int Key:FeetToAdd){
        Data->Changes.Add(Key,BedEnd);if(Key>=0)Cells[Key]=BedEnd;Dirty=true;
    }
    for(const auto& Pair:Data->Changes)
    {
        if(Pair.Value!=Water && Pair.Value!=Air)continue;
        int XY=(Pair.Key%(Size*Size)+Size*Size)%(Size*Size);
        FIntVector P(XY%Size-Origin,XY/Size-Origin,(Pair.Key-XY)/(Size*Size));
        if(In(P))Disturb(P);
    }
    Relief.SetNum(Across*Across);
    Chunks.SetNum(Across*Across);
    Detail.Init(0,Across*Across);
}

void AValePawn::Rebuild(int CX,int CY,bool LiquidOnly)
{
    using namespace Vale;
    Mesh GroundMesh, Liquid, FortMesh;
    for(int Z=Depths.FindRef(CX+CY*Across);Z<Height;Z++)
    for(int Y=CY*Chunk-Origin;Y<(CY+1)*Chunk-Origin;Y++)
    for(int X=CX*Chunk-Origin;X<(CX+1)*Chunk-Origin;X++)
    {
        FIntVector P(X,Y,Z);
        uint8 B=At(P);
        if(!B || RotorOwners.Contains(P) || (LiquidOnly && B!=Water) || (Falls.Num() && InFlight(P)))continue;
        if(B==Water){LiquidCell(Liquid,P);continue;}
        bool Built=FortSight && FortPieces.Contains(P);
        Mesh& Solid=Built?FortMesh:GroundMesh;
        if(B>=Bed && B<=BedEnd){Solid.Furniture(FVector(P)*100+FVector(50,50,0),B);continue;}
        if(B==Lantern)Lamps.Add(P);
        uint32 Seed=(X*3917u+Y*7121u+Z*4517u)*2654435761u;
        if(B==Meadow && Seed%7==0 && !At(P+Directions[4]))
        {
            // The little meadow tufts disappear when their parent block is dug up.
            FVector Base=FVector(P)*100+FVector(28+Seed%40,26+(Seed/11)%46,100);
            for(int J=0;J<3;J++){
                double H=4+((Seed>>(J*4))%11);
                Solid.Box(Base+FVector(15*J-15,12+6*(J%2),H),FVector(3,4,H),J==1?FColor(73,145,17,16):FColor(31,99,11,12));
            }
            Solid.Box(Base+FVector(0,0,14),FVector(4,4,14),FColor(29,90,13,15));
            Solid.Box(Base+FVector(6,0,12),FVector(8,6,5),FColor(57,124,13,15));
            Solid.Box(Base+FVector(0,0,31),FVector(10,10,7),Seed%3==0?FColor(255,47,27,48):Seed%3==1?FColor(255,166,12,48):FColor(255,246,193,48));
        }
        for(int I=0;I<6;I++)
        {
            FIntVector Q=P+Directions[I];
            uint8 Other=(RotorOwners.Contains(Q) || (Falls.Num() && InFlight(Q)))?uint8(Air):At(Q);
            // A fading wall must not leave a hole in the hillside behind it.
            if(Other && Other!=Water && !(Other>=Bed && Other<=BedEnd)){
                bool NeighborBuilt=FortSight && FortPieces.Contains(Q);
                if(NeighborBuilt?Built:Other<Bed)continue;
            }
            if(Q.Z<Bottom)continue;
            float Shade[4];
            auto Dark=[this](FIntVector A){uint8 K=At(A);return K && K!=Water;};
            for(int K=0;K<4;K++)
            {
                FIntVector A=Right[I]*(K==1||K==2?1:-1),D=Up[I]*(K>=2?1:-1);
                bool L=Dark(Q+A),R=Dark(Q+D);
                Shade[K]=1.f-.19f*(L&&R?3:L+R+Dark(Q+A+D));
            }
            int V=255-((X*317+Y*259+Z*31)&15);
            FColor Tint(V,V,V,B==Lantern?255:18);
            FVector Center=FVector(P)*100+FVector(50);
            FVector Half(50);
            // Reserve the last atlas cells for the damp lip of the waterline.
            int MaterialTile=Tile(B,Directions[I].Z);
            if(B==Sand || B==Granite || B==Loam || B==Clay){
                bool AtShore=Other==Water;
                if(I==4 && !AtShore)for(int J=0;J<4;J++)if(At(P+Directions[J])==Water){AtShore=true;break;}
                if(AtShore)MaterialTile=White+1+(B==Sand?0:B==Granite?1:B==Loam?2:3);
            }
            Solid.Face(Center,Half,I,MaterialTile,Tint,Shade);
        }
    }
    auto* C=Chunks[CX+CY*Across].Get();
    if(!LiquidOnly && Relief[CX+CY*Across])ReliefQueue.AddUnique(CX+CY*Across);
    if(!LiquidOnly){
        GroundMesh.Finish(C,0,Rich && Surface?Surface.Get():Land.Get());
        if(FortSight)FortMesh.Finish(C,2,FortSight);
    }
    Liquid.Finish(C,1,Ripples?Ripples.Get():Lake.Get());
}

void AValePawn::SetCell(FIntVector P,uint8 B,bool Constructed)
{
    ++BlockRevision;
    using namespace Vale;
    const int Key=Index(P.X,P.Y,P.Z);
    if(SiegeId>=0){
        if(Constructed && B && B!=Water)FortPieces.Add(P);
        else FortPieces.Remove(P);
    }
    if(At(P)==Ram && Data->Machines.FindRef(P)>=6 && B!=Ram){
        auto Q=P+MachineAxes[Data->Machines.FindRef(P)%6];
        if(At(Q)==Shaft)Change(Q,Air);
    }
    if(B<Lever || (B>LiveLever && B<LaserBlock)){Data->Machines.Remove(P);Data->Fuses.Remove(P);}
    else if(B==LaserBlock)Data->Machines.Add(P,1);else Data->Machines.FindOrAdd(P);
    Data->Recover.Remove(P);Data->RestoreIn.Remove(P);
    Currents.Remove(Key);
    BrokenTraps.Remove(P);
    Data->Fracture.Remove(Key);
    Data->MovedNatural.Remove(Key);
    if(B==Lantern)Lamps.Add(P);else Lamps.Remove(P);
    LampTimer=0;
    if(Key>=0)Cells[Key]=B;
    if(P.Z<=0)NoteDepth(Key);
    Data->Changes.Add(Key,B);
    Disturb(P);
    Dirty=true;
}

void AValePawn::Change(FIntVector P,uint8 B,bool Constructed)
{
    SetCell(P,B,Constructed);
    RefreshColumn(P);
}

void AValePawn::RefreshColumn(FIntVector P)
{
    using namespace Vale;
    // Include diagonal neighbors because vertex occlusion samples across seams.
    for(int Y=(P.Y+Origin-1)/Chunk;Y<=FMath::Min(Across-1,(P.Y+Origin+1)/Chunk);Y++)
    for(int X=(P.X+Origin-1)/Chunk;X<=FMath::Min(Across-1,(P.X+Origin+1)/Chunk);X++)if(Detail[X+Across*Y]==2)Rebuild(X,Y);
    Dirty=true;
}

void AValePawn::Atmosphere()
{
    using namespace Vale;
    auto* AirSky=NewObject<USkyAtmosphereComponent>(this);
    AirSky->SetMobility(EComponentMobility::Movable);
    AirSky->SetSkyLuminanceFactor(FLinearColor(.72f,1.65f,2.15f));
    AirSky->SetMieScatteringScale(.002f);
    AirSky->RegisterComponent();
    Sunlight=NewObject<UDirectionalLightComponent>(this);
    Sunlight->SetMobility(EComponentMobility::Movable);
    Sunlight->SetAtmosphereSunLight(true);
    Sunlight->SetDynamicShadowDistanceMovableLight(12500);
    Sunlight->SetDynamicShadowCascades(4);
    Sunlight->SetLightSourceAngle(2.8f);
    Sunlight->RegisterComponent();
    Sky=NewObject<USkyLightComponent>(this);
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetLowerHemisphereColor(FLinearColor(.075f,.085f,.11f));
    Sky->SetRealTimeCapture(true);
    Sky->RegisterComponent();
    auto* Fog=NewObject<UExponentialHeightFogComponent>(this);
    Mist=Fog;
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->SetWorldLocation(FVector(6400,6400,1300));
    Fog->SetFogDensity(.023f);
    Fog->SetFogHeightFalloff(.28f);
    Fog->SetFogInscatteringColor(FLinearColor(.43f,.68f,.93f));
    Fog->SetVolumetricFog(true);
    Fog->SetStartDistance(850);
    Fog->RegisterComponent();
    Lighting();

    // A seed-specific distant skyline surrounds the streamed terrain.
    Mesh Skyline;
    FRandomStream Ridge(WorldSeed+251);
    for(int I=0;I<39;I++){
        double Angle=I*2*PI/39;
        double Distance=Ridge.RandRange(31200,38200);
        int Steps=Ridge.RandRange(4,17);
        FVector Center(Distance*FMath::Cos(Angle),Distance*FMath::Sin(Angle),0);
        for(int J=0;J<Steps;J++){
            double Radius=130+(Steps-J)*245.;
            FVector Point=Center+FVector(J*140,0,J*545+200);
            FColor Shade=J>Steps-5?FColor(175,206,232,62):J>6?FColor(40,72,97,44):FColor(16,63,64,37);
            Skyline.Box(Point,FVector(Radius,Radius,275),Shade);
            for(int Side:{-1,1}){
                double D=Radius*(1.06+Side*.12);
                FVector Spur=Center+FVector(J*140+Side*D,Side*D*.49,J*545+30);
                Skyline.Box(Spur,FVector(Radius*.52,Radius*.68,281),J>Steps-4?FColor(211,240,255,75):Shade);
            }
        }
    }
    auto* Peaks=NewObject<UProceduralMeshComponent>(this);
    Peaks->ComponentTags.Add(TEXT("Skyline"));
    Peaks->SetupAttachment(Cam);
    Peaks->SetAbsolute(true,true,true);
    Peaks->SetCastShadow(false);
    Peaks->RegisterComponent();
    Skyline.Finish(Peaks,0,Land);
    Mesh Clouds;
    FRandomStream R(844);
    for(int I=0;I<75;I++)
    {
        FVector P(R.RandRange(-15500,27500),R.RandRange(-15500,27500),R.RandRange(6100,8400));
        for(int K=0;K<5;K++)
            Clouds.Box(P+FVector(K*390,R.RandRange(-3,3)*180,0),FVector(420,490,100*R.RandRange(1,3)),FColor(255,252,244,155));
    }
    auto* CloudMesh=NewObject<UProceduralMeshComponent>(this);
    CloudMesh->ComponentTags.Add(TEXT("Skyline"));
    CloudMesh->SetupAttachment(Cam);
    CloudMesh->SetAbsolute(true,true,true);
    CloudMesh->SetRelativeLocation(FVector(0,0,900));
    CloudMesh->SetCastShadow(false);
    CloudMesh->RegisterComponent();
    Clouds.Finish(CloudMesh,0,Land);
}

void AValePawn::Lighting()
{
    using namespace Vale;
    float H=Data->Hour;
    float Wave=FMath::Sin((H-6)*PI/12);
    float Daylight=FMath::SmoothStep(-.30f,.23f,Wave);
    float Warm=1-FMath::SmoothStep(.04f,.79f,FMath::Abs(Wave));
    auto Hue=FMath::Lerp(FLinearColor(1,.83f,.61f),FLinearColor(1,.36f,.12f),Warm);
    if(Rich){
        // The skylight captures the current sky into its HDR cube, including dusk.
        Hue=FMath::Lerp(FLinearColor(1,.87f,.72f),FLinearColor(1,.43f,.18f),Warm);
        Mist->SetFogDensity(.034f+.020f*Warm);
    }
    Sunlight->SetWorldRotation(FRotator(-6-56*FMath::Abs(Wave),42+12*(H-9)+(Wave<0?180:0),0));
    Sunlight->SetIntensity(FMath::Lerp(Rich?.96f:.72f,Rich?7.6f:6.f,Daylight));
    FLinearColor BaseLight=FMath::Lerp(FLinearColor(.36f,.61f,1),Hue,Daylight);
    FLinearColor Haze=FMath::Lerp(FLinearColor(.014f,.031f,.094f),FLinearColor(.10f,.57f,.91f),Daylight);
    if(Rich){
        FLinearColor Horizon=FMath::Lerp(FLinearColor(.29f,.53f,.76f),FLinearColor(.94f,.47f,.26f),Warm);
        Haze=FMath::Lerp(FLinearColor(.032f,.069f,.16f),Horizon,Daylight);
    }
    if(Data->StormLeft>0 && Data->Discoveries.IsValidIndex(Data->StormIndex)){
        float SkyWeight=FMath::Min(1.f,Data->StormLeft/6.f);
        auto Tint=StormColor(Data->Discoveries[Data->StormIndex].Z);
        BaseLight=FMath::Lerp(BaseLight,Tint,.48f*SkyWeight);
        Haze=FMath::Lerp(Haze,Tint*(.15f+.6f*Daylight),.80f*SkyWeight);
    }
    if(Rich)Cam->PostProcessSettings.BloomIntensity=.24f+.13f*(1-Daylight);
    Sunlight->SetLightColor(BaseLight);
    Sky->SetIntensity(FMath::Lerp(Rich?1.45f:1.10f,Rich?2.48f:1.35f,Daylight));
    Mist->SetFogInscatteringColor(Haze);
}
void AValePawn::Day(float Dt)
{
    bool Dark=Night();
    float Before=Data->Hour;
    Data->Hour=SiegeId>=0?(WaveNo?20.f:13.f):FMath::Fmod(Before+Dt/(Dark?22.f:45.f),24.f);
    if(int(Before*6)!=int(Data->Hour*6))Dirty=true;
    if(Survival && Before<18.5f && Data->Hour>=18.5f)Tell(TEXT("Dusk approaches   /   Find a bed or draw a weapon"),6);
    if(Dark!=Night())Tell(Night()?(Survival?TEXT("Nightfall   /   The ground stirs"):TEXT("Nightfall")):TEXT("Dawn"),4);
    SunTimer-=Dt;
    if(SunTimer<=0 || Dark!=Night()){Lighting();SunTimer=.2f;}
}
