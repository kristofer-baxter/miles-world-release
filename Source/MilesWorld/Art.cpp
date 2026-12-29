#include "Vale.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"

namespace Vale
{
const TCHAR* Name(int Id)
{
    static const TCHAR* Names[]={
        TEXT("Air"),TEXT("Meadow"),TEXT("Loam"),TEXT("Granite"),TEXT("Cedar"),TEXT("Pine"),TEXT("Cedar boards"),TEXT("Dune sand"),TEXT("Red brick"),TEXT("Sun lamp"),
        TEXT("Birch"),TEXT("Amber leaves"),TEXT("Snow"),TEXT("Slate tile"),TEXT("Lagoon"),TEXT("Clay"),TEXT("Moss stone"),TEXT("Copper ore"),TEXT("Marble"),
        TEXT("Ocean dye"),TEXT("Saffron"),TEXT("Coral"),TEXT("Mint"),TEXT("Plum"),TEXT("Obsidian"),TEXT("Ruby ore"),TEXT("Glacier"),TEXT("Gold"),TEXT("Target"),TEXT("Bed"),TEXT("Supply chest"),TEXT("Table"),TEXT("Chair"),TEXT("Bookshelf"),TEXT("Bed"),TEXT("Switch"),TEXT("Power wire"),TEXT("Motor"),TEXT("Piston"),TEXT("Blast charge"),TEXT("Echo charge"),TEXT("Signal lamp"),TEXT("Live switch"),TEXT("Piston head"),TEXT("Crypt door"),TEXT("Relic altar"),TEXT("Laser"),TEXT("Snap trap"),TEXT("Spikes")
    };
    return Names[FMath::Clamp(Id,0,int(Count)-1)];
}

int Tile(int Id,int Up)
{
    if(Id==Meadow) return Up>0?Meadow:Up<0?Loam:GrassEdge;
    if((Id==Cedar || Id==Birch) && Up) return Rings;
    return Id;
}

// Standard quality shares the same UVs and uses the dry base colour.
static constexpr int ShoreTiles[]={Sand,Granite,Loam,Clay};
static_assert(White+UE_ARRAY_COUNT(ShoreTiles)<64);
// Each face uses its own 16x16 tile. Clustered noise creates veins and bark grain.
static FColor Texel(int B,int X,int Y)
{
    static constexpr uint32 Swatches[]={
        0,0x83b94d,0x995f40,0x92929c,0x84482c,0x33805a,0xd79451,0xf4d58c,0xc95f47,0xffde73,
        0xe7dac0,0xffad2f,0xeffaff,0x495771,0x199cb8,0xc87557,0x6f8746,0x89808a,0xe5d5cd,
        0x2876b9,0xf7af28,0xf16667,0x53d2aa,0x9450a9,0x342c46,0x625775,0x95dae9,0xf9bc31,
        0,0xab2543,0xac6827,0xca9351,0x7a4831,0x703527,0xab2543,0x994927,0x19324c,0x426580,0x7a5439,0xdd221e,0x642ea6,0x155052,0x267954,0xb7975c,0x25323f,0x684b23,0x74223f,0x175665,0x454355,0x975939,0xe8ac63,0xffffff
    };
    auto Hash=[](uint32 A,uint32 C) {
        uint32 N=A*18907u+C*33767u+91733u;
        N=(N^(N>>13))*0x45d9f3bu; return int((N^(N>>16))%101);
    };
    if(B>White && B<=White+int(UE_ARRAY_COUNT(ShoreTiles)))B=ShoreTiles[B-White-1];
    if(B>White)return FColor::White;
    uint32 Base=Swatches[B];
    int Grain=Hash(X+37*B,Y), Patch=Hash(X/2,Y/2+B);
    int V=(Grain-50)/5+(Patch-50)/4;
    int Edge=FMath::Min(FMath::Min(X,15-X),FMath::Min(Y,15-Y));
    switch(B)
    {
    case Lever:case LiveLever:case Wire:case Rotor:case Ram:case ChargeBox:case EchoBox:case Beacon:case Shaft:case Hatch:case Reliquary:case LaserBlock:case Snare:case Spikes:{
        int U=FMath::Abs(X*2-15),W=FMath::Abs(Y*2-15);
        if(Edge==0)Base=0x191625;
        if(U==13 && W==13)Base=0xffc357;
        if(B==Lever||B==LiveLever){if(U<6 && W<12)Base=0x191d31;if(U<6 && FMath::Abs(Y-(B==Lever?10:5))<3)Base=0xffde96;}
        if(B==Wire && U<=5 && W<=5)Base=0xe99431;
        if(B==Rotor && U+W<14)Base=U+W<7?0xe9ae47:0x242336;
        if((B==Ram||B==Shaft) && (Y%5==2||U>10))Base=0xedac41;
        if((B==ChargeBox||B==EchoBox) && W<6)Base=U==W?0x181224:0xffefcb;
        if(B==LaserBlock && U+W<14)Base=U+W<=4?0xffeeee:U+W<=8?0xff183a:0x200f23;
        if(B==Snare && Edge>=2)Base=U+W==12?0x65ffe4:U+W<12?0x0b1929:0x258190;
        if(B==Spikes && Edge>1 && (Y>10 || FMath::Abs(X%5-2)*3<Y-2))Base=X%5<3?0xe0f8ff:0x7c95b5;
        if(B==Beacon && Edge>2)Base=0x639690;
        if((B==Hatch||B==Reliquary) && (U+W==12||U+W<=4))Base=B==Hatch?0x5efbdd:0xffcc46;
        break;}
    case White: return FColor::White;
    case BedEnd:case Bed: if(Y<4)Base=0xfff6e2;else if(Y>11)Base=0x663219;break;
    case Chest: if(Y==5||X==1||X==14)Base=0x412415;if(X>6&&X<10&&Y>3&&Y<9)Base=0xffc838;break;
    case Shelf: if(Y%5 && X%3)Base=X%2?0x328484:0xe89822;break;
    case Practice:
    {
        int R=(X*2-15)*(X*2-15)+(Y*2-15)*(Y*2-15);
        Base=R<16?0xffbd38:R<52?0xb62535:R<100?0xfff5cb:R<182?0xef3c32:R<224?0xfff5cb:0x774022;
        V/=2;
        break;
    }
    case GrassEdge:
        if(Y<3+Hash(X/2,9)%4) return Texel(Meadow,X,Y);
        if(Y<7) V-=18;
        break;
    case Meadow: if(Grain>93) V+=23; break;
    case Needles: case Honey: V+=(Patch>48?12:-18)+(Grain>84?22:0);break;
    case Cedar: V+=Hash(X,Y/7)%48-27; if(X%5==1) V-=22;break;
    case Birch: if((Y%5==1 && Hash(X/4,Y)>50)||Grain==4) Base=0x514247;break;
    case Boards: if(Y%4==0 || (X+Y/4*7)%16==0) V-=53; else if(Y%4==1) V+=13;break;
    case Rings: if((FMath::Max(FMath::Abs(X-8),FMath::Abs(Y-7))%3)==1) V-=39; if(!Edge)Base=0x764226;break;
    case Brick: if(Y%4==0 || (X+Y/4*4)%8==0) Base=0xd4b497;else V+=Hash((X+Y/4*4)/8,Y/4)%30-16;break;
    case Moss: if(Patch<48) Base=0x797b70;break;
    case Granite: if(Patch<13) V-=15;break;
    case Copper: case Ruby: if(Patch>76) Base=B==Copper?0xf69052:0xff3463;break;
    case Marble: if((X+Y/2+Grain%3)%13<2) V-=24;break;
    case Lantern: if(Edge<2 || (Edge==2 && Grain<50)) Base=0x9b4c28; else if(Edge>4) Base=0xfffbd0;break;
    case Water: V=Hash(X/5,Y)%17-9; if(Patch>78 && Y%3==0) V+=24;break;
    case Frost: if((X+Y)%8<2)V+=25;break;
    case Slate: case Gold: if(!Edge)V-=32;else if(Edge==1)V+=12;break;
    default: V/=2;break;
    }
    auto Channel=[V](uint32 N){return uint8(FMath::Clamp(int(N&255)+V,0,255));};
    return FColor(Channel(Base>>16),Channel(Base>>8),Channel(Base));
}

static UTexture2D* Texture(TArray<FColor>& Pixels,int W,int H)
{
    UTexture2D* T=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),Pixels.Num()*4));
    T->Filter=TF_Nearest;
    T->SRGB=true;
    T->NeverStream=true;
    T->UpdateResource();
    return T;
}
}

void AValePawn::Art()
{
    using namespace Vale;
#if !MILES_SOURCE_EDITION
    Cover=FImageUtils::ImportFileAsTexture2D(FPaths::ProjectContentDir()/TEXT("Splash/MilesWorld.png"));
#endif
    TArray<FColor> Pixels;
    Pixels.SetNum(128*128);
    for(int Y=0;Y<128;Y++) for(int X=0;X<128;X++)
        Pixels[X+Y*128]=Texel(X/16+8*(Y/16),X%16,Y%16);
    auto* Base=LoadObject<UMaterial>(nullptr,TEXT("/Game/M_Cedar.M_Cedar"));
    checkf(Base,TEXT("Missing M_Cedar material"));
    Land=UMaterialInstanceDynamic::Create(Base,this);
    Lake=UMaterialInstanceDynamic::Create(Base,this);
    UTexture2D* T=Texture(Pixels,128,128);
    Land->SetTextureParameterValue(TEXT("Atlas"),T);
    Lake->SetTextureParameterValue(TEXT("Atlas"),T);
    Lake->SetScalarParameterValue(TEXT("Roughness"),0.16f);

    SurfaceArt();
    {
        if(auto* Sight=LoadObject<UMaterial>(nullptr,TEXT("/Game/M_FortSight.M_FortSight"))){
#if WITH_EDITOR
            // A cold shader cache can briefly hide a newly placed wall.
            Sight->EnsureIsComplete();
#endif
            PetSight=UMaterialInstanceDynamic::Create(Sight,this);
            PetSight->SetTextureParameterValue(TEXT("Atlas"),T);
            PetSight->SetScalarParameterValue(TEXT("Focus"),.46f);
            if(SiegeId>=0){
                FortSight=UMaterialInstanceDynamic::Create(Sight,this);
                FortSight->SetTextureParameterValue(TEXT("Atlas"),T);
            }
        }
    }
    // Rasterize isometric block previews from the same texture data as the world.
    for(int B=0;B<Count;B++)
    {
        Pixels.Init(FColor::Transparent,64*64);
        for(int Y=0;Y<64;Y++) for(int X=0;X<64;X++)
        {
            int D=FMath::Abs(2*X-63);
            int Edge=32-D/4;
            if(Y<D/4 || Y>=Edge+32) continue;
            int U=Y<Edge?(2*Y+X-32)/4:X/2%16;
            int V=Y<Edge?(2*Y-X+32)/4:(Y-Edge)/2;
            FColor C=Texel(Tile(B,Y<Edge),FMath::Clamp(U,0,15),FMath::Clamp(V,0,15));
            float Shade=Y<Edge?1.f:X<32?0.86f:0.65f;
            Pixels[X+Y*64]=FColor(C.R*Shade,C.G*Shade,C.B*Shade);
        }
        Icons.Add(Texture(Pixels,64,64));
    }
    GearArt();
}

void AValePawn::SurfaceArt()
{
    using namespace Vale;
    auto* Master=LoadObject<UMaterial>(nullptr,TEXT("/Game/M_ValeSurface.M_ValeSurface"));
    if(!Master)return;
    Surface=UMaterialInstanceDynamic::Create(Master,this);
    constexpr int N=64,W=N*8,H=N*8;
    TArray<FColor> Base,TexReliefMap;
    Base.SetNum(W*H);TexReliefMap.SetNum(W*H);
    FRandomStream Rand(84579);
    for(int Slot=0;Slot<=White+int(UE_ARRAY_COUNT(ShoreTiles));Slot++)
    {
        float Elev[N*N];
        bool AtShore=Slot>White;
        int B=AtShore?ShoreTiles[Slot-White-1]:Slot;
        int First=(Slot%8)*N+(Slot/8)*N*W;
        for(int Y=0;Y<N;Y++)for(int X=0;X<N;X++)
        {
            auto Color=Texel(B,X/4,Y/4);
            bool Metal=B==Gold || (B==Copper && Color.R>190);
            bool Gem=B==Ruby && Color.R>190;
            bool Wood=B==Cedar || B==Birch || B==Boards;
            float A=X*.11f,C=Y*.11f;
            float Cloud=FMath::PerlinNoise2D(FVector2D(A+B*5,C));
            float Grain=Rand.FRandRange(-1,1);
            float Ridge=FMath::Sin((Wood && B!=Boards?X:Y)*1.45f+Cloud*3);
            float Luma=(Color.R+Color.G+Color.B)/765.f;
            float V=Cloud*.16f+Grain*.053f;
            float D=FMath::Min(FMath::Min(X,Y),FMath::Min(N-X-1,N-Y-1));
            float TexRelief=(Luma-.5f)*1.5f+V;
            int Rough=180+int(Cloud*42+Grain*13);
            if(Wood){V+=Ridge*.074f;TexRelief+=Ridge*.06f;Rough=157+int(Ridge*25);}
            if(B==Marble || B==Frost || B==Slate)Rough=82+int(Cloud*39);
            if(B==Brick && Color.G>145){TexRelief-=.64f;Rough=220;}
            if(B==Boards){
                bool Seam=(Y/4)%4==0 || (X/4+Y/16*7)%16==0;
                TexRelief+=Seam?-.42f:.08f;
                Rough=Seam?195:111+int(Cloud*30+Ridge*18);
            }
            if(B==Granite || B==Slate || B==Marble){
                float Vein=FMath::Abs(FMath::Sin(A+C*.65f+Cloud*4));
                float Fleck=Vein<.12f?.16f:0.f;
                V+=Fleck;TexRelief+=Fleck*.48f;
                Rough=(B==Granite?158:B==Slate?99:63)+int(Cloud*39-Fleck*128);
            }
            if(B==Meadow || B==Needles || B==Honey){
                V+=Cloud*.13f;
                Rough=175+int(Cloud*38);
                TexRelief+=Cloud*.35f;
            }
            if(Gem || Metal){Rough=Gem?36:61;TexRelief+=.32f;}
            if(B==Water)
            {
                float Wave=FMath::Sin(2*PI*(Y*3+FMath::Sin(2*PI*X/N)*3)/N);
                V=Wave*.035f;TexRelief=Wave*.19f+FMath::Sin(2*PI*(X+Y*2)/N)*.32f;Rough=36;
                Color=FColor(13,149,165);
            }
            else if(B!=White)
            {
                TexRelief-=FMath::Max(0.f,2.6f-D)*.28f;
                if(!D)V-=.09f;
            }
            if(AtShore){
                float Film=FMath::SmoothStep(-.46f,.31f,Cloud+.07f*Grain);
                V-=.12f+.18f*Film;
                Rough=FMath::RoundToInt(106-68*Film);
                TexRelief*=1-.66f*Film;
            }
            if(B==White){V=TexRelief=0;Rough=160;}
            auto Shade=[V](int K){return uint8(FMath::Clamp(FMath::RoundToInt(K*(1+V)),0,255));};
            Base[First+X+Y*W]=FColor(Shade(Color.R),Shade(Color.G),Shade(Color.B),FMath::Clamp(Rough,12,245));
            Elev[X+Y*N]=TexRelief;
            TexReliefMap[First+X+Y*W].A=Metal?196:0;
        }
        for(int Y=0;Y<N;Y++)for(int X=0;X<N;X++)
        {
            auto Sample=[&](int A,int C){return Elev[(A+N)%N+N*((C+N)%N)];};
            FVector Normal(Sample(X-1,Y)-Sample(X+1,Y),Sample(X,Y-1)-Sample(X,Y+1),1.32);
            FVector Enc=Normal.GetSafeNormal()*.5+FVector(.5);
            int K=First+X+Y*W;
            auto Mask=TexReliefMap[K].A;
            TexReliefMap[K]=FLinearColor(Enc.X,Enc.Y,Enc.Z).ToFColor(true);
            TexReliefMap[K].A=Mask;
        }
    }
    Surface->SetTextureParameterValue(TEXT("Atlas"),Texture(Base,W,H));
    Surface->SetTextureParameterValue(TEXT("Detail"),Texture(TexReliefMap,W,H));
    if(auto* WaterBase=LoadObject<UMaterial>(nullptr,TEXT("/Game/M_ValeWater.M_ValeWater")))
        Ripples=UMaterialInstanceDynamic::Create(WaterBase,this);
}

void AValePawn::GearArt()
{
    using namespace Vale;
    constexpr uint32 Cyan=0x4cebd2,Deep=0x128796,Steel=0xc1faff,GoldEdge=0xffb437;
    for(int Id=0;Id<GearCount;Id++)
    {

        TArray<FColor> Pix;
        Pix.Init(FColor::Transparent,32*32);
        auto Dot=[&](int X,int Y,uint32 Hex){
            if(X>0 && Y>0 && X<31 && Y<31) Pix[X+32*Y]=FColor(Hex>>16,Hex>>8,Hex);
        };
        if(Id==Bow || Id==Volley)
        {
            for(int Y=2;Y<=29;Y++)
            {
                int D=FMath::Abs(2*Y-31);
                int X=24-(D*D)/48;
                for(int J=0;J<4;J++)Dot(X-J,Y,J==3?0x874632:D<7?Deep:D>21?GoldEdge:J==0?0xffcf70:0xde7936);
                Dot(7,Y,Steel);
                if(Id==Volley){Dot(10,Y,GoldEdge);Dot(X,Y,0xff405b);}
            }
            for(int X=3;X<=29;X++)
            {
                Dot(X,15,0xffdf8d);Dot(X,16,0x944523);
                for(int J=0;J<=3;J++)if(X>=25 && X+J<=29){Dot(X,15-J,Steel);Dot(X,16+J,Cyan);}
                if(X<8){Dot(X,14-X%3,0xff5243);Dot(X,17+X%3,0xff5243);}
            }
        }
        else
        {
            // Local coordinates along and perpendicular to the handle.
            for(int Y=1;Y<31;Y++)for(int X=1;X<31;X++)
            {
                int A=X+31-Y, B=X+Y-31, D=FMath::Abs(B);
                uint32 Shade=B<0?Steel:B>1?Deep:Cyan;
                if(A>=5 && A<=45 && D<=2)Dot(X,Y,B<0?0xffbe69:B==0?0xd88237:0x92412c);
                if((A<10 || (A>14 && A<18)) && A>=6 && D<=2)Dot(X,Y,GoldEdge);
                if(Id==Pick && D<19 && FMath::Abs(A-(46-D*D/32))<5-D/5)
                    Dot(X,Y,A>46-D*D/32?Steel:A<45-D*D/32?Deep:Cyan);
                if(Id==Axe && A>=33 && A<=48 && B>=-13 && B<=4 && (B<-5 || A>=38))
                    Dot(X,Y,B<-10?Steel:B<-6?Cyan:Deep);
                if(Id==Spade && A>=35 && A<=53 && D<=FMath::Min(7,FMath::Min(A-32,54-A)))Dot(X,Y,Shade);
                if(Id==Staff){
                    if(D<=2 && A<=42 && A>=6)Dot(X,Y,B<0?0xbd80ff:0x542393);
                    if(A>=32 && A<=46 && (D<=4 || (D>=6 && D<=9 && A>=37)))Dot(X,Y,GoldEdge);
                    if(FMath::Abs(A-47)+D<=9)Dot(X,Y,D<3?0xffdfff:B<0?0xeb71ff:0x992bff);
                }
                if(Id==Hammer && A>=32 && A<=49 && D<=16)Dot(X,Y,D>10?GoldEdge:A<39?0x873d2c:0xf58742);
                if(Id==Blade && A>=18 && A<=55 && D<=FMath::Min(5,56-A))Dot(X,Y,B<0?0xddedee:0x788998);
                if(Id==Blade && A>=16 && A<=20 && D<11)Dot(X,Y,A>17?GoldEdge:0xb56028);
                if(Id==Lance && A>=40 && A<=56 && D<=FMath::Min(6,(57-A)/2))Dot(X,Y,Shade);
                if((Id==Pick || Id==Axe) && A>=42 && A<=47 && D<=2)Dot(X,Y,GoldEdge);
            }
        }
        auto Out=Pix;
        for(int I=0;I<Pix.Num();I++)if(Pix[I].A)
            for(int J:{-32,-1,1,32})if(!Pix[I+J].A)Out[I+J]=FColor(25,24,43);
        Icons.Add(Texture(Out,32,32));
    }
}
