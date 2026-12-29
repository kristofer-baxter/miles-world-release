#include "PatrolGear.h"
#include "Talents.h"
#include "WildlifeDetail.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Components/AudioComponent.h"

void AValePawn::Species(int Kind,int Variant,int Id)
{
    Vale::Mesh Body,Legs[2],PatrolRig[4];
    Vale::Mesh* Output=&Body;
    int Pattern=Variant%10, Palette=Variant/10%10;
    auto Tint=[&Palette](uint32 Hex){
        auto Color=FLinearColor::FromSRGBColor(FColor(Hex>>16,Hex>>8,Hex)).ToFColor(false);
        if(Hex!=0x22192c && Palette)
        {
            FLinearColor Hue=FLinearColor::FromSRGBColor(FColor(Hex>>16,Hex>>8,Hex)).LinearRGBToHSV();
            Hue.R=FMath::Fmod(Hue.R+Palette*36.f,360.f);
            Hue.G=FMath::Min(1.f,Hue.G+.12f);
            Color=Hue.HSVToLinearRGB().ToFColor(false);
        }
        Color.A=46;
        return Color;
    };
    auto Box=[&](int X,int Y,int Z,int L,int W,int H,uint32 C){
        Output->Box(FVector(X,Y,Z),FVector(L,W,H)*.5,Tint(C));
    };
    constexpr uint32 Ink=0x22192c, Cream=0xfff2d2, Rust=0xf26b21, Rose=0xff9794, Brown=0x7c472c;
    int Length=0,Width=0,Leg=0;
    uint32 Fur=Ink;
    if(Kind>=19){
        Width=13;Leg=54;Fur=Ink;
        constexpr uint32 Dyes[]={0xe3451a,0x0da3ed,0x46b744,0x9948ea};
        uint32 Cape=Dyes[Kind-19];
        Box(0,0,87,42,48,72,Cape);
        Box(0,0,70,46,50,10,Brown);
        Box(21,0,71,5,13,10,0xffcb29);
        Box(-8,0,144,49,56,60,Ink);
        Box(11,0,143,30,48,43,Variant==200?0xbb744b:0xffcd86);
        Box(-2,0,171,59,61,16,Cape);
        Box(-3,0,182,44,47,9,Cape);
        Box(26,0,161,5,44,6,0xffcd44);
        for(int D:{-1,1}){
            Box(27,D*12,150,4,6,7,Ink);
            if(Variant==200)Output=&PatrolRig[D>0?0:1];
            Box(1,D*31,99,22,14,42,Cape);
            Box(8,D*31,74,17,14,14,Brown);Output=&Body;
        }
        if(Variant==200){
            const auto& Scout=Herd[Id];
            int Tier=Scout.KitTier;
            const uint32 Steel=0xa3bcc4,Slate=0x485771,Gold=0xffc747;
            if(Tier>=1)for(int D:{-1,1}){
                auto& Boot=Legs[D==1];
                Boot.Box(FVector(3,D*13,11),FVector(15,12,10),Tint(Slate));
                Boot.Box(FVector(0,D*13,22),FVector(13,12,3),Tint(Steel));
            }
            if(Tier>=2){
                Box(-2,0,173,62,64,13,Steel);Box(-2,0,182,46,54,9,Slate);
                for(int D:{-1,1})Box(21,D*25,150,14,12,32,Steel);
                Box(29,0,172,4,15,14,Cape);
            }
            if(Tier>=4){
                Box(0,0,95,50,54,42,Slate);
                Box(25,0,102,5,50,20,Steel);Box(28,0,98,5,14,26,Cape);
                for(int D:{-1,1})Box(0,D*33,117,32,19,16,Steel);
            }
            if(Scout.Crowned){
                Box(-2,0,183,51,58,9,0xffac12);
                for(int Side:{-1,1})Box(-2,Side*23,194,14,10,18,0xffda46);
                Box(24,0,185,9,17,17,0x6bfff1);
                Box(1,0,111,47,53,16,0xd68417);
            }
            Box(27,0,132,6,49,16,Ink);
            int Weapon=Vale::PatrolGear(Scout,Id).Weapon;
            Output=&PatrolRig[3];
            Herd[Id].HeavyGrip=Vale::TwoHanded(Weapon);
            if(Tier>=3 && !Herd[Id].HeavyGrip){
                Box(24,-40,88,10,42,61,Brown);
                Box(30,-40,88,5,36,51,Cape);
                for(int D:{-1,1})Box(32,-40+D*20,88,5,5,61,Tier>=6?Gold:Steel);
                Box(34,-40,88,6,16,16,Gold);
            }
            Output=&PatrolRig[2];
            if(Weapon==Vale::Lance){
                Box(21,35,104,8,8,132,Brown);Box(21,35,179,15,15,26,Gold);
                Box(21,35,192,9,9,12,Cream);
            }else if(Weapon==Vale::Hammer){
                Box(21,35,105,8,8,96,Brown);Box(21,35,153,58,28,31,0xe8894b);
                for(int D:{-1,1})Box(21+D*29,35,153,8,31,33,Slate);
            }else if(Weapon==Vale::Bow){
                Box(25,36,85,9,9,57,Brown);Box(2,36,85,2,2,98,Cream);
                for(int D:{-1,1})for(int J=0;J<3;J++)Box(20-J*9,36,85+D*(29+J*9),10,10,12,J==2?Gold:Brown);
                Box(43,36,85,77,4,4,Cream);Box(81,36,85,9,7,7,Steel);
            }else{
                Box(22,36,77,8,8,34,Brown);Box(22,36,93,31,10,8,Gold);
                Box(22,36,122,14,8,53,Tier>=5?0xee284b:Steel);
                Box(22,36,152,7,7,9,Cream);Box(27,36,119,5,9,42,Tier>=5?0xff8d64:Cream);
            }
            Output=&Body;
            Box(-27,0,95,17,42,44,Brown);Box(-27,0,108,19,44,9,0xffcd44);
        }
    }
    else if(Kind==18)
    {
        // Moonstep. Half extents in cm, doubled by the boss scale.
        // Rest pose surface area on a 1 cm grid: 80% black, 20% white.
        const FColor Jet(9,10,14,52), Snowcap(236,240,255,62), Nose(1,1,2,30);
        auto Coat=[&](int X,int Y,int Z,int A,int B,int H,FColor Color){
            Body.Box(FVector(X,Y,Z),FVector(A,B,H),Color);
        };
        Coat(0,0,181,79,21,20,Jet);
        Coat(47,0,176,32,25,32,Jet);
        Coat(-61,0,178,24,23,23,Jet);
        Coat(10,0,158,26,19,10,Jet);
        Coat(64,0,211,21,20,31,Jet);
        Coat(74,0,237,19,17,24,Jet);
        Coat(86,0,261,27,22,22,Jet);
        Coat(113,0,252,21,16,11,Snowcap);
        Coat(117,0,264,18,13,6,Jet);
        Coat(135,0,264,7,14,7,Nose);
        Coat(113,0,245,17,16,2,Nose);
        Coat(113,0,276,1,5,6,Snowcap);
        Coat(100,0,283,13,5,1,Snowcap);
        Coat(79,0,174,3,14,23,Snowcap);
        Coat(85,0,210,2,12,19,Snowcap);
        Coat(93,0,235,2,9,9,Snowcap);
        for(int D:{-1,1}){
            Coat(74,D*17,294,10,7,14,Jet);
            Coat(71,D*19,312,6,5,6,Jet);
            Coat(85,D*17,295,1,3,8,Nose);
            Coat(110,D*16,270,5,4,4,Snowcap);
            Coat(115,D*16,270,1,2,3,Nose);
            Coat(104,D*22,270,6,1,4,Snowcap);
            Coat(104,D*23,270,2,1,3,Nose);
            Coat(59,D*23,178,12,4,25,Jet);
            for(int F:{-1,1}){
                auto& Limb=Legs[F!=D];
                int X=F*60,Y=D*16,T=F>0?29:21;
                Limb.Box(FVector(X,Y,136),FVector(10,8,26),Jet);
                Limb.Box(FVector(X-(F<0?7:0),Y,95),FVector(7,7,22),Jet);
                int Paw=X-(F<0?13:0);
                Limb.Box(FVector(Paw,Y,44+T),FVector(6,6,32-T),Jet);
                Limb.Box(FVector(Paw,Y,12+T),FVector(6,6,T),Snowcap);
                Limb.Box(FVector(Paw+4,Y,6),FVector(11,8,6),Snowcap);
            }
        }
        Coat(-97,0,183,14,8,8,Jet);
        Coat(-121,0,176,12,8,8,Jet);
        Coat(-141,0,167,11,7,7,Jet);
        Coat(-157,0,161,10,6,6,Snowcap);
        Coat(-171,0,164,5,5,5,Snowcap);
    }
    else if(Kind>=10)
    {
        bool Brute=Kind==11 || Kind==16;
        constexpr uint32 Skins[]={0x69ae8a,0x75538a,0xd44514,0x70dfff,0xa0ed32,0xaa2344,0x626c88,0x925ae2};
        Length=0;Width=14;Leg=56;Fur=0x342849;
        uint32 Skin=Skins[Kind-10];
        if(SiegeId>=0 && Id>=38 && Id<=42){
            if(Id==38){
                Box(27,0,106,32,82,39,0x482239);
                Box(47,0,106,12,74,25,0xffb32b);
                for(int D:{-1,1})Box(32,D*34,131,10,10,29,0xffdf84);
            }else if(Id==39){
                for(int D:{-1,1})for(int N=0;N<3;N++)
                    Box(57,D*36+N*6-6,121,11,4,26,0x65eed7);
            }else if(Id==40 && WaveNo>=2){
                Box(6,0,173,62,58,13,0xb76a10);
                Box(37,0,170,8,21,17,0xffec66);
                for(int D:{-1,1})Box(54,D*37,100,10,21,45,0x96acbf);
            }
        }
        if(Kind==12){
            Box(0,0,93,83,88,84,0x562126);
            Box(43,0,94,9,51,51,0xff7700);Box(49,0,94,6,27,27,0xffec51);
            Box(0,0,181,11,11,28,Ink);Box(0,0,200,20,20,20,0xffb224);
        }
        for(int D:{-1,1}){
            if(Kind==13){Box(0,D*31,170,40,20,51,0x36cfff);Box(0,D*31,196,16,15,25,Cream);}
            if(Kind==14){Box(-24,D*24,156,63,10,14,Skin);Box(-48,D*24,170,20,11,16,Skin);}
            if(Kind==15){Box(29,D*11,128,7,7,18,Cream);Box(-18,D*50,106,23,32,68,0x8e1642);}
            if(Kind==16){Box(0,D*43,118,69,49,49,0x4a5567);Box(0,D*43,144,28,21,20,0xc3d0dc);}
            if(Kind==17)for(int J=0;J<3;J++)Box(-20,D*(41+J*17),120+J*14,16,18,80-J*14,J==2?0xffdc38:Skin);
        }
        Box(0,0,88,42,56,68,Brute?0x362343:0x255267);
        Box(4,0,145,53,54,51,Skin);
        Box(7,0,170,51,54,8,Ink);
        Box(31,0,135,3,24,7,Ink);
        for(int D:{-1,1})
        {
            Box(31,D*13,151,4,12,8,Brute?0xff3705:0xffdc53);
            Box(24,D*37,108,68,18,22,Skin);
            Box(2,D*37,112,30,22,26,Brute?0xb14930:0x254150);
            if(Brute)Box(0,D*24,178,16,11,35,Cream);
        }
    }
    else if(Kind==0) // red fox
    {
        Length=24; Width=12; Leg=24;
        Box(0,0,37,67,36,34,Rust);
        Box(22,0,35,25,37,26,Cream);
        Box(32,0,56,36,44,36,Rust);
        Box(54,0,48,18,25,14,Cream);
        Box(64,0,52,6,11,7,Ink);
        Box(-42,0,41,28,23,23,Rust);
        Box(-61,0,50,28,24,24,Rust);
        Box(-80,0,56,15,23,23,Cream);
        for(int D:{-1,1})
        {
            Box(30,D*15,80,13,12,19,Ink);
            Box(37,D*15,78,4,7,12,Rose);
            Box(51,D*13,59,4,6,8,Ink);
            Box(54,D*12,61,2,3,3,Cream);
            Box(38,D*20,65,13,6,4,0xbf401a);
            Box(41,D*22,51,8,6,6,Cream);
            Box(-29,D*17,46,9,5,7,0xcd481a);
            Box(43,D*21,47,16,5,9,Cream);
        }
    }
    else if(Kind==1) // woolly ram
    {
        Length=29; Width=17; Leg=29; Fur=Brown;
        Box(0,0,53,91,61,56,Cream);
        Box(36,0,69,35,56,48,0xfff9e5);
        Box(54,0,65,32,40,36,0x593836);
        Box(61,0,85,25,45,13,Cream);
        Box(71,0,56,9,24,12,0xd38479);
        Box(-49,0,61,17,18,19,Cream);
        for(int D:{-1,1})
        {
            Box(71,D*12,69,4,7,8,Ink);
            Box(52,D*25,80,32,14,13,0xe0a752);
            Box(39,D*26,69,12,15,20,0xc38b49);
        }
    }
    else if(Kind==2) // alpine hare
    {
        Length=14; Width=10; Leg=10; Fur=Cream;
        Box(0,0,24,41,29,32,0xd1c6bc);
        Box(15,0,40,24,28,22,Cream);
        Box(-24,0,25,13,16,15,Cream);
        Box(29,0,38,5,7,5,Rose);
        for(int D:{-1,1})
        {
            Box(13,D*8,62,9,8,28,Cream);
            Box(18,D*8,62,3,5,21,Rose);
            Box(28,D*9,43,3,5,6,Ink);
        }
    }
    else if(Kind==3) // antlered stag
    {
        Length=36; Width=16; Leg=64; Fur=0x573027;
        Box(0,0,83,106,45,49,0xbd6941);
        Box(42,0,111,29,34,67,0xac5735);
        Box(56,0,139,51,35,35,0xc47b45);
        Box(82,0,134,13,29,17,0x493339);
        Box(-54,0,94,18,17,18,Cream);
        for(int D:{-1,1})
        {
            Box(70,D*18,144,10,5,9,Ink);
            Box(36,D*23,152,22,17,9,Brown);
            Box(47,D*12,168,7,7,31,0xf4c782);
            Box(47,D*23,181,7,28,7,0xf4c782);
            Box(47,D*35,189,7,7,22,0xf4c782);
            Box(47,D*20,189,7,7,16,0xf4c782);
            for(int K=0;K<3;K++) Box(-26+K*17,D*23,91-K%2*7,7,3,7,Cream);
        }
    }
    else if(Kind==9) // little owl
    {
        Length=6;Width=9;Leg=8;Fur=0xffb132;
        Box(0,0,26,32,35,40,Brown);
        Box(12,0,24,13,30,27,Cream);
        Box(2,0,52,38,47,32,0x915632);
        Box(26,0,46,13,9,10,0xffbf29);
        for(int D:{-1,1})
        {
            Box(22,D*11,55,5,19,19,Cream);
            Box(26,D*11,55,5,13,14,Ink);
            Box(29,D*11,59,2,4,4,Cream);
            Box(0,D*19,70,16,8,11,Brown);
            Box(-4,D*19,27,29,7,29,0x734329);
        }
    }
    else
    {
        static constexpr uint32 Scales[]={0x389587,0x5273ab,0x90b946,0xdc5744,0x73412b};
        uint32 Skin=Scales[Kind-4], Gold=0xffbc39;
        Length=Kind==7?0:52; Width=30; Leg=Kind==4?89:Kind==7?91:60;
        Fur=Skin;
        int Z=Leg+37;
        Box(0,0,Z,158,94,102,Skin);
        Box(8,0,Z-38,123,82,34,Kind==8?Brown:Cream);
        if(Kind!=8)for(int I=0;I<5;I++)
            Box(-89-I*27,0,Z+I*(Kind==4?-7:6),37,58-I*10,58-I*10,Skin);
        int HX=101,HZ=Z+22;
        if(Kind==4)
        {
            // Tall lake grazer with a stepped neck and golden crest.
            for(int I=0;I<6;I++)
            {
                Box(61+I*10,0,Z+44+I*33,48,47,50,Skin);
                Box(84+I*10,0,Z+44+I*33,7,36,34,Cream);
                Box(35+I*10,0,Z+55+I*33,15,14,22,Gold);
            }
            HX=128;HZ=Z+236;
            for(int I=0;I<4;I++)Box(-65+I*28,0,Z+56,14,12,15,Gold);
        }
        if(Kind==5)
        {
            Box(71,0,Z+51,24,143,115,0x334a72);
            Box(83,0,Z+66,9,125,70,Skin);
            for(int I=-3;I<=3;I++)Box(72,I*20,Z+107-3*FMath::Abs(I),19,12,31,Gold);
            for(int D:{-1,1})for(int I=0;I<3;I++)Box(117+I*12,D*24,HZ+35+I*11,21,15-I*3,19,Cream);
            Box(152,0,HZ+17,11,12,27,Cream);
        }
        if(Kind==6)
        {
            for(int I=-4;I<=4;I++)
            {
                int H=78-FMath::Abs(I)*13;
                Box(21*I,0,Z+40+H/2,18,15,H,0xe05e35);
                Box(21*I,0,Z+40+H,10,11,10,Gold);
            }
            for(int D:{-1,1})Box(-170,D*13,Z+39,12,12,42,Cream);
            HZ=Z-23;
        }
        if(Kind==7)
        {
            Box(58,0,Z+51,73,79,94,Skin);
            HZ=Z+102;HX=101;
            Box(130,0,HZ,106,78,53,Skin);
            if(Kind*500+Variant==Talents::Crown){
                Palette=0;
                for(int I=-2;I<=2;I++){
                    Box(112,I*14,HZ+35,19,14,12,0xffbb20);
                    Box(112,I*14,HZ+43,11,11,I%2?9:22,0xffdc33);
                    Box(123,I*14,HZ+36,5,8,8,0x41fffd);
                }
            }
            Box(135,0,HZ-39,78,67,13,0x792f39);
            for(int D:{-1,1})
            {
                Box(68,D*47,Z-18,47,16,18,Skin);
                Box(166,D*40,HZ+9,9,4,6,Ink);
                Box(115,D*40,HZ+23,42,11,8,0xa13621);
                for(int J=0;J<5;J++)Box(134+J*9,D*40,HZ-13+(J%2)*4,6,4,6,0xf2743d);
                for(int I=0;I<5;I++)Box(112+I*16,D*33,HZ-31,9,8,13,Cream);
            }
        }
        if(Kind==8)
        {
            Box(64,0,Z+36,84,111,97,Skin);
            for(int I=0;I<5;I++)Box(139+I*6,0,HZ-21-I*14,24,24,22,Brown);
            for(int D:{-1,1})
            {
                Box(75,D*59,HZ,24,30,65,Brown);
                Box(155,D*25,HZ-34,81,10,14,Cream);
                Box(192,D*25,HZ-20,10,10,30,Cream);
            }
        }
        Box(HX,0,HZ,72,72,64,Skin);
        if(Kind<7)Box(HX+33,0,HZ-10,38,59,31,Skin);
        for(int D:{-1,1})
        {
            Box(HX+8,D*(Kind==7?41:37),HZ+10,17,7,20,Ink);
            Box(HX+12,D*(Kind==7?45:41),HZ+15,6,3,7,Cream);
            Box(HX+6,D*(Kind==7?45:41),HZ+6,7,3,9,Gold);
            for(int J=0;J<5;J++)Box(-64+J*26,D*47,Z-5-(J%3)*4,9,5,8,Kind==8?Brown:Skin);
            for(int J=0;J<4;J++)Box(-53+J*29,D*47,Z+15+(J%2)*11,19,5,19,Kind==8?Brown:Gold);
        }
    }
    // Ten stripe patterns, ten palettes and five builds per family.
    int Rump=Kind==0?38:Kind==1?57:Kind==2?27:Kind==3?86:Kind==9?28:Leg+35;
    int Span=Kind==9?14:Kind==7?45:Length;
    int Side=Kind==0?18:Kind==1?31:Kind==2?15:Kind==3?23:Kind==9?23:47;
    for(int I=0;I<4;I++)if(Kind<18 && (Pattern&(1<<I)))for(int D:{-1,1})
        Box((2*I-3)*Span/4,D*Side,Rump,Span/4+2,4,Span/2+4,Cream);
    int Foot=Kind>=10?12:Kind<4||Kind==9?5:Kind==7?24:15;
    for(int A:{-1,1})for(int B:{-1,1})if(Kind!=18 && ((Kind!=7 && Kind<10)||A==1))
        Legs[A==B].Box(FVector(A*Length,B*Width,Leg*.5),FVector(Foot,Foot,Leg*.5),Tint(Fur));
    auto& Animal=Herd[Id];
    Animal.Parts.Reset();
    Animal.DetailedCoat=WildlifeDetail::ShouldDetail(Animal,Rich,Data->Feet);
    for(int I=0;I<3;I++)
    {
        while(!Wildlife.IsValidIndex(3*Id+I))
        {
            auto* NewPart=NewObject<UProceduralMeshComponent>(this);
            NewPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            NewPart->RegisterComponent();
            Wildlife.Add(NewPart);
        }
        auto* C=Wildlife[3*Id+I].Get();
        float Scale=Herd[Id].Scale;
        C->SetWorldScale3D(FVector(Scale,Scale,Scale*(.92f+.04f*(Variant/100))));
        auto& Geometry=I?Legs[I-1]:Body;
        // Mesh::Box emits six quads. Derive collision from the same vertices
        // so new horns, necks, tails and differently sized coats stay covered.
        for(int V=0;V<Geometry.Vertices.Num();V+=24)
        {
            FBox Bounds(ForceInit);
            for(int J=0;J<24;J++)Bounds+=Geometry.Vertices[V+J]*C->GetComponentScale()/100.;
            if(I)
            {
                double SwingRoom=Kind==18?.161:Kind>=4 && Kind<=8?.231:.061;
                Bounds.Min.X-=SwingRoom;Bounds.Max.X+=SwingRoom;
                Bounds.Min.Z=Kind==18?FMath::Max(.0001,Bounds.Min.Z):.0001;Bounds.Max.Z+=.105;
            }
            else {Bounds.Min.Z-=.009;Bounds.Max.Z+=.03;}
            Bounds.Max.Z+=Kind==2?.25:Kind==9?1.08:0;
            Animal.Parts.Add(Bounds);
        }
        if(!I)Animal.LegsStart=Animal.Parts.Num();
        // Render detail only after baking the original movement and combat hulls.
        if(Animal.DetailedCoat){
            WildlifeDetail::Carve(Geometry,Kind,Variant,I);
            Output=&Geometry;
            if(!I)WildlifeDetail::Features(Kind,Box);
            else if(Kind<=9){
                for(int A:{-1,1})for(int B:{-1,1})if((A==B)==(I==2) && (Kind!=7 || A==1)){
                    int X=A*Length,Y=B*Width;
                    if(Kind>=4 && Kind<=8){
                        Box(X+3,Y,13,Foot*2+7,Foot*2+4,23,Fur);
                        for(int J=-1;J<=1;J++)Box(X+Foot+7,Y+J*Foot*2/3,6,14,Foot/2,11,Kind==8?0xc58e5e:Cream);
                    }else if(Kind==9){
                        for(int J=-1;J<=1;J++)Box(X+5,Y+J*3,2,11,2,3,0xffba46);
                    }else{
                        Box(X+2,Y,4,14,11,7,Kind==2?Cream:0x39212a);
                        if(Kind==0)Box(X,Y,21,12,12,12,0xc84015);
                        if(Kind==3)Box(X,Y,49,13,13,31,0xa6542c);
                    }
                }
            }
        }
        Geometry.Finish(C,0,Id==44 && PetSight?PetSight.Get():Land.Get());
    }
    // Shoulder and grip pivots stay independent of the navigation hull.
    if(Id>=53 && Id<85){
        int BaseSlot=(Id-53)*4;
        if(PatrolParts.Num()<BaseSlot+4)PatrolParts.SetNum(BaseSlot+4);
        const FVector OriginPoint[]={{0,31,118},{0,-31,118},{21,35,81},{24,-40,88}};
        for(int J=0;J<4;J++){
            auto& Part=PatrolParts[BaseSlot+J];
            auto& Piece=PatrolRig[J];
            if(Piece.Vertices.IsEmpty()){
                if(Part){Part->ClearAllMeshSections();Part->SetVisibility(false);}
                continue;
            }
            if(!Part){
                Part=NewObject<UProceduralMeshComponent>(this);
                Part->SetupAttachment(Wildlife[Id*3]);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part->RegisterComponent();
            }
            for(auto& V:Piece.Vertices)V-=OriginPoint[J];
            Piece.Finish(Part,0,Land);Part->SetVisibility(true);
        }
        if(Animal.Scout())PosePatrol(Id,0);
    }
}

bool AValePawn::FindGround(FVector& Location) const
{
    using namespace Vale;
    int X=FMath::FloorToInt32(Location.X),Y=FMath::FloorToInt32(Location.Y);
    if(!In({X,Y,0}))return false;
    int Z=Height-1;
    while(Z>0 && !At({X,Y,Z}))--Z;
    int B=At({X,Y,Z});
    if(B!=Meadow && B!=Snow && B!=Sand && B!=Clay && B!=Granite && B!=Loam)return false;
    Location.Z=Z+1;
    return true;
}

const TCHAR* AValePawn::Family(int Kind) const
{
    static const TCHAR* Names[]={TEXT("Fox"),TEXT("Ram"),TEXT("Hare"),TEXT("Stag"),TEXT("Suncrest sauropod"),
        TEXT("Triceratops"),TEXT("Stegosaurus"),TEXT("Tyrannosaurus"),TEXT("Woolly mammoth"),TEXT("Little owl"),TEXT("Bog zombie"),TEXT("Grave titan"),TEXT("Cinder pod"),TEXT("Rime witch"),TEXT("Night dart"),TEXT("Blood thorn"),TEXT("Iron husk"),TEXT("Storm caller"),TEXT("Moonstep"),TEXT("Ember scout"),TEXT("Tide scout"),TEXT("Root scout"),TEXT("Sky scout")};
    return Names[Kind];
}

void AValePawn::Invite()
{
    int K=NextGuest;
    auto& C=Herd[K];
    bool Giant=K>=4 && K<=8;
    FVector Ahead=FRotator(0,Data->Look.Yaw,0).Vector();
    for(int I=0;I<96;I++)
    {
        FVector Point=Data->Feet+Ahead*(Giant?8.+I%10:4.+I%6)+FVector(-Ahead.Y,Ahead.X,0)*((I%2?1:-1)*((I+1)/10));
        if(!FindGround(Point))continue;
        if(Giant)
        {
            FVector Left=Point+FVector(-1,-1,0),Right=Point+FVector(1,1,0);
            if(!FindGround(Left)||!FindGround(Right)||FMath::Abs(Left.Z-Right.Z)>2)continue;
        }
        float Facing=(Data->Feet-Point).Rotation().Yaw+42;
        if(!Fit(K,Point,Facing,true) && !Fit(K,Point,Facing-84,true))continue;
        C.Goal=Point;
        C.Wait=9;
        if(C.Health<=0)C.Health=C.MaxHealth();
        C.Windup=C.Alert=0;
        C.CallIn=0;
        CallingGuest=K;
        CallDelay=0;
        for(int J=0;J<3;J++)Wildlife[K*3+J]->SetVisibility(true);
        Tell(FString::Printf(TEXT("%s   /   %03d"),K*500+C.Variant==Talents::Crown?TEXT("Starcrown Rex"):Family(K),C.Variant+1),3);
        NextGuest=(K+1)%10;
        return;
    }
    Tell(TEXT("Look toward open ground and try B again"));
}

void AValePawn::Animals(float Dt)
{
    NatureTime+=Dt;
    constexpr int Population=44;
    if(!Falloff)
    {
        Falloff=NewObject<USoundAttenuation>(this);
        auto& A=Falloff->Attenuation;
        A.bAttenuate=true;
        A.bSpatialize=true;
        A.AttenuationShapeExtents=FVector(300);
        A.FalloffDistance=3200;
        for(int I=0;I<10;I++)
#if !MILES_SOURCE_EDITION
            Voices.Add(LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Call%d.Call%d"),I,I)));
#else
            Voices.Add(nullptr);
#endif
#if !MILES_SOURCE_EDITION
        UE_LOG(LogTemp,Display,TEXT("Wildlife sound bank loaded: %d"),!Voices.Contains(nullptr));
#endif
    }
    CallDelay-=Dt;
    auto& R=WildlifeRand;
    auto& Feet=Data->Feet;
    for(int I=0;I<Population;I++)
    {
        bool New=I>=Herd.Num();
        if(New)Herd.AddDefaulted();
        auto& C=Herd[I];
        bool Undead=I>=38;
        int K=C.Kind=Undead?(New?10:C.Kind):I<10?I:(I%5==4?9:I%4);
        bool Giant=K>=4 && K<=8;
        const bool Boss=I==43;
        if(Boss && !Night() && Data->HoundDefeated){Data->HoundDefeated=false;Dirty=true;}
        const bool Assault=Undead && SiegeId>=0 && WaveNo>0;
        const bool FinalPush=Assault && WaveNo==Vale::Trials[SiegeId].Waves;
        if(Undead && (SiegeId>=0?(!WaveNo || (Boss?(SiegeId!=7 || WaveNo!=Vale::Trials[SiegeId].Waves):I-38>=FMath::Min(5,FMath::Min(Vale::Trials[SiegeId].Cap,WaveNo+2)+(FinalPush?1:0)))):(!Night() || (Boss && Data->HoundDefeated))))
        {
            if(C.Pos.Z>=0)Stow(I);
            if(Boss)C.Health=0;
            C.Wait=SiegeId>=0?(I-38)*.45f:(I-38)*3.5f;
            continue;
        }
        if(Undead && SiegeId>=0 && C.Pos.Z<0 && !Boss)C.Wait=FMath::Min(Pincer()?3.2f:4.f,C.Wait);
        if(!New && C.Pos.Z<0 && (C.Wait-=Dt)>0)continue;
        if(New || FVector::Dist2D(C.Pos,ClosestScout(C.Pos))>65 || C.Pos.Z<0)
        {
            C.Pos.Z=-1;
            if(Undead){K=C.Kind=Boss?18:SiegeId>=0 && Vale::Trials[SiegeId].Mob?Vale::Trials[SiegeId].Mob:10+R.RandRange(0,7);C.Fury=0;}
            if(Assault){
                Raiders[I-38]=FRaider();
                if(I==38 && (FinalPush || WaveNo%3==0))C.Kind=K=11;
                if(I==41 && FinalPush)C.Kind=K=12;
                if(I==42 && FinalPush)C.Kind=K=19+(WorldSeed%4);
            }
            C.DuelTarget=-1;C.ClashDraw=0;
            C.Detour=C.RamIn=C.Windup=C.Alert=C.Bite=C.Panic=0;
            C.Variant=New && I<4 && !WorldSeed?200:R.RandRange(0,499);
            if(Undead)C.Variant=200;
            if(!Boss || New || C.Health<=0)C.Health=C.MaxHealth();
            if(Assault && I>=38 && I<=43)Contributors[I-38]=0;
            constexpr float Builds[]={1.f,1.52f,.76f,1.13f,.65f,1.04f,1.31f,1.12f};
            C.Scale=Boss?2.f:Undead?Builds[(K-10)%8]*R.FRandRange(.86f,1.16f):(Giant?1.8f:1.f)*(.82f+.09f*(C.Variant/100));
            C.CallIn=R.FRandRange(2,22);
            if(Assault && I==40 && WaveNo>=2)C.Scale=.78f;
            Species(K,C.Variant,I);
            FVector Focus=Feet;
            if(Assault)Focus=Fort;
            if(Hosting && !Assault){
                int PlayerCount=1;
                for(auto& Part:Scouts)if(Part && Part->IsVisible())PlayerCount++;
                int PickPlayer=I%PlayerCount;
                for(auto& Part:Scouts)if(Part && Part->IsVisible() && --PickPlayer==0){Focus=Part->GetComponentLocation()*.01;break;}
            }
            const bool Split=Assault && Pincer() && !Boss;
            for(int Trial=0;Trial<(Boss?250:Giant?128:Split?96:32);Trial++)
            {
                FVector Try=Focus+FVector(R.FRandRange(-39,39),R.FRandRange(-39,39),0);
                if(Split && Trial<80){
                    // Search the assigned sector before falling back to the rest of the valley.
                    FVector Lane=RaidPoint(I)-Fort;
                    double Radius=Trial==0?Lane.Size2D():10.+(Trial*7%11);
                    double Angle=Trial==0?0.:(Trial%2?1:-1)*(1+(Trial*17)%39);
                    Try=Fort+Lane.GetSafeNormal2D().RotateAngleAxis(Angle,FVector::UpVector)*Radius;
                }
                else if(Assault && Trial<20)Try=RaidPoint(I)+FVector(R.FRandRange(-.22,.22)*Trial*.9,R.FRandRange(-.22,.22)*Trial*.9,0);
                if(New && !Trial && I<4)
                {
                    const FVector Offsets[]={{4,1,0},{6,-3,0},{3,-1,0},{7,4,0}};
                    Try=Focus+Offsets[I];
                }
                else if(New && !Trial && K==4 && !WorldSeed)Try=FVector(48,77,0);
                else if(FVector::Dist2D(Try,Focus)<(Giant?16:10))continue;
                if(Boss && FVector::Dist2D(Try,Focus)<14)continue;
                if(Undead && FVector::Dist2D(Try,Focus)>23)continue;
                if(!FindGround(Try))continue;
                if(Undead && (FMath::Abs(Try.Z-Focus.Z)>9 || At({FMath::FloorToInt32(Try.X),FMath::FloorToInt32(Try.Y),int(Try.Z)-1})==Vale::Water))continue;
                if(Giant)
                {
                    bool Clear=true;
                    for(int X=-2;X<=2;X+=2)for(int Y=-2;Y<=2;Y+=2)
                    {
                        FVector Around=Try+FVector(X,Y,0);
                        if(!FindGround(Around)||FMath::Abs(Around.Z-Try.Z)>2)Clear=false;
                    }
                    if(!Clear && Trial<26) continue;
                }
                if(!Fit(I,Try,(Focus-Try).Rotation().Yaw+R.FRandRange(-34,34),true))continue;
                if(Test && Pincer() && Assault)UE_LOG(LogTemp,Display,TEXT("PINCER id=%d time=%.1f x=%.1f y=%.1f hp=%d"),I,RoundTime,Try.X-Fort.X,Try.Y-Fort.Y,C.Health);
                C.Rising=Undead?1.65f:0;
                if(Boss){C.CallIn=0;Tell(TEXT("Moonstep   /   The midnight hound"),3);}
                if(Undead){
                    auto FloorCell=FIntVector(FMath::FloorToInt32(Try.X),FMath::FloorToInt32(Try.Y),int(Try.Z)-1);
                    Burst(FloorCell,At(FloorCell),false);
                    Sound(false,At(FloorCell));
                }
                C.Goal=Try;
                C.Wait=I<4?6:R.FRandRange(0,4);
                C.Phase=R.FRandRange(0,6);
                break;
            }
            if(C.Pos.Z<0)C.Wait=1;
            for(int J=0;J<3;J++)Wildlife[3*I+J]->SetVisibility(C.Pos.Z>=0);
        }
        if(C.Pos.Z<0)continue;
        C.CallIn-=Dt;
        if(C.Rising>0)
        {
            C.Rising=FMath::Max(0.f,C.Rising-Dt);
            FVector Root=C.Pos*100-FVector(0,0,(Boss?322:214)*C.Scale*(C.Rising/1.65f));
            for(int J=0;J<3;J++)Wildlife[3*I+J]->SetWorldLocationAndRotation(Root,FRotator(0,C.Turn,0));
            continue;
        }
        int VoiceIndex=Boss?0:Undead?(K==11?7:3):K;
        if(C.CallIn<=0 && CallDelay<=0 && Voices[VoiceIndex] && FVector::Dist(Feet,C.Pos)<30 && !Menu && (CallingGuest<0||CallingGuest==I))
        {
            // Each variant has its own pitch and spectral balance. Spatial attenuation
            // and the shared cooldown keep groups from drowning out the music.
            float Pitch=Boss?.35f:Undead?.52f:(Giant?.73f:.94f)+.00075f*(499-C.Variant);
            auto* Sound=UGameplayStatics::SpawnSoundAtLocation(this,Voices[VoiceIndex],C.Pos*100+FVector(0,0,Giant?225:48),
                FRotator::ZeroRotator,Giant?.76f:.57f,Pitch,0.f,Falloff);
            if(Sound)
            {
                if(Test)UE_LOG(LogTemp,Display,TEXT("VALE CALL family=%d variant=%d"),K,C.Variant);
                Sound->SetLowPassFilterEnabled(true);
                Sound->SetLowPassFilterFrequency(3500.f+float(C.Variant*137%11500));
            }
            C.CallIn=R.FRandRange(19,44);
            CallDelay=R.FRandRange(2.7,5.1);
            CallingGuest=-1;
        }
        C.Wait-=Dt;
        if(CaughtUntil.FindRef(I)>MachineClock){C.Windup=0;continue;}
        if(Undead && SiegeId>=0)C.Alert=5;
        FVector Away=C.Pos-Feet;
        C.Panic-=Dt;C.RamIn-=Dt;if(Undead)C.Detour-=Dt;
        C.Fury-=Dt;
        bool AttackingFort=Assault && (RaidRole(I)!=0 || K==12);
        if(AttackingFort && (I==42 || (I==39 && !Pincer())) && K!=12){
            FVector Scout=ClosestScout(C.Pos),Impact;
            if(FVector::DistSquared(Scout,C.Pos)<25 &&
                !Strike(C.Pos+FVector(0,0,1),Scout+FVector(0,0,1),0,Impact,0,true)){
                AttackingFort=false;Raiders[I-38].Work=0;
            }
        }
        bool Chasing=Survival && !AttackingFort && Hunt(I,Dt);
        if(C.Pos.Z<0)continue;
        // Animals can answer a hunter's blow without entering player combat.
        if(!Undead && C.ClashDraw>0 && Herd.IsValidIndex(C.DuelTarget)){
            auto& Hunter=Herd[C.DuelTarget];
            if(Hunter.Pos.Z<0 || !Hunter.Scout() || Chasing)C.ClashDraw=0;
            else if((C.ClashDraw-=Dt)<=0){
                FVector Chest=Hunter.Pos+FVector(0,0,1),Hit;
                FVector Close=C.Bounds.GetClosestPointTo(Chest);
                for(const auto& Part:C.Hull){
                    FVector P=Part.GetClosestPointTo(Chest);
                    if(&Part==&C.Hull[0] || FVector::DistSquared(P,Chest)<FVector::DistSquared(Close,Chest))Close=P;
                }
                if(FVector::Dist(Close,Chest)<(Giant?3.:2.) && !Strike(Close,Chest,0,Hit,0,true)){
                    Hunter.Health=FMath::Max(0,Hunter.Health-Hunter.Absorb(K==7?32:Giant?21:K==0?6:10,C.Pos));
                    if(FVector::Dist(Chest,Feet)<28){
                        Burst(FIntVector(Hunter.Pos+FVector(0,0,1)),Vale::Copper,false);
                        ContactAudio(Vale::Hammer,Vale::Copper,.25f);
                    }
                    if(!Hunter.Health){Shatter(C.DuelTarget,false);Stow(C.DuelTarget);Hunter.Wait=25;}
                }
            }
        }
        bool Flee=!Chasing && (Away.Size()<(Giant?4.8:2.6) || C.Panic>0);
        if(Chasing)C.Goal=C.Windup>0?C.Pos:ClosestScout(C.Pos);
        else if(Flee || (C.Wait<=0 && FVector::Dist2D(C.Pos,C.Goal)<.09))
        {
            C.Goal=C.Pos+(Flee?Away.GetSafeNormal2D()*5:FVector(R.FRandRange(-6,6),R.FRandRange(-6,6),0));
            C.Wait=0;
        }
        if(AttackingFort){
            if(CaughtUntil.FindRef(I)>MachineClock)continue;
            RaidOrder(I,Dt,Chasing);
            if(C.Pos.Z<0 || Menu==13)continue;
        }
        if(Assault){
            FVector Scout=ClosestScout(C.Pos),Offset=C.Pos-Scout;
            if(FMath::Abs(Offset.Z)<1.6 && Offset.Size2D()<1.18){
                FVector Dir=Offset.IsNearlyZero() || Offset.Size2D()<.01?FRotator(0,I*60,0).Vector():Offset.GetSafeNormal2D();
                C.Goal=Scout+Dir*1.14;
                C.Detour=0;
            }
        }
        FVector Delta=C.Goal-C.Pos;
        if(Undead && C.Detour>0 && C.Windup<=0)Delta=Delta.RotateAngleAxis(C.Sidestep,FVector::UpVector);
        bool Moving=Delta.Size2D()>.09;
        double Step=FMath::Min(Delta.Size2D(),Dt*(Chasing?(Undead?((Boss?(C.Health<=450?7.2:5.8):K==14?7.7:K==16?2.65:K==11?4.25:5.1)*(C.Fury>0?1.4:1.)):Giant?5.65:6.2):Flee?5.:K==2?2.6:1.65));
        if(!Undead && Submerged(C.Pos))Step*=.68;
        FVector Next=C.Pos+Delta.GetSafeNormal2D()*Step;
        float Heading=Moving?FMath::FixedTurn(C.Turn,float(Delta.Rotation().Yaw),Dt*280.f):C.Turn;
        bool Accepted=!Undead && Moving && C.Windup<=0
            ?SteerAnimal(I,Delta.GetSafeNormal2D(),Step,Heading,Giant && (Chasing || Flee))
            :Advance(I,Next,Heading);
        if(Undead && !Accepted && Moving && C.Windup<=0)
        {
            for(double Angle:{0.,40.,-40.,85.,-85.,125.,-125.})
            {
                Next=C.Pos+Delta.GetSafeNormal2D().RotateAngleAxis(Angle,FVector::UpVector)*Step;
                if(Advance(I,Next,C.Turn))
                {
                    if(Angle!=0 && C.Detour<=0){C.Detour=.38f;C.Sidestep=Angle;}
                    Accepted=true;break;
                }
            }
        }
        if(!Accepted)
        {
            C.Goal=C.Pos;
            C.Wait=R.FRandRange(.5,2.5);
            FVector Here=C.Pos;
            if(!Fit(I,Here,C.Turn,false)){Stow(I);continue;}
            Moving=false;
        }
        if(Moving)
        {
            C.Phase+=Dt*(Boss?(Chasing?10.f:4.f):(Flee||Chasing)?16.f:8.f);
            if(FVector::Dist2D(C.Pos,C.Goal)<.09)C.Wait=R.FRandRange(1,5);
        }
        FRotator Yaw(0,C.Turn,0);
        float Stride=Moving?FMath::Sin(C.Phase):0;
        FVector Base=C.Pos*100;
        if(!Undead && C.ClashDraw>0 && Herd.IsValidIndex(C.DuelTarget)){
            double Dip=FMath::Sin(C.ClashDraw*PI/.42);
            Base+=(Herd[C.DuelTarget].Pos-C.Pos).GetSafeNormal2D()*(-9.*Dip);
            Base.Z+=6*Dip;
        }
        if(AttackingFort && I==39 && Raiders[1].Work>0){
            Base.Z+=FMath::SmoothStep(.4f,1.55f,Raiders[1].Work)*125;
            Stride=FMath::Sin(NatureTime*19);
        }
        if(Boss && C.Windup>0)Base.Z-=12*FMath::Sin(PI*C.Windup/.94f);
        if(K==12 && C.Windup>0)Base.Z+=FMath::Abs(FMath::Sin(NatureTime*19))*18;
        const bool Paddling=!Undead && Submerged(C.Pos);
        if(Paddling){
            Stride=FMath::Sin(NatureTime*10+I)*(Moving?1.f:.28f);
            Base.Z+=FMath::Sin(NatureTime*5+I)*2.5;
        }else if(K==2)Base.Z+=FMath::Abs(Stride)*25;
        else if(K==9)Base.Z+=Moving?95+FMath::Abs(Stride)*12:0;
        float Breath=FMath::Sin(NatureTime*2+I)*.8f;
        Wildlife[I*3]->SetWorldLocationAndRotation(Base+FVector(0,0,Breath+FMath::Abs(Stride)*2),Yaw);
        for(int J=0;J<2;J++)
        {
            float T=J?Stride:-Stride;
            if(Paddling){
                FVector Paddle(T*(Giant?18:6),0,3+3*FMath::Cos(NatureTime*10+I+J*PI));
                Wildlife[I*3+J+1]->SetWorldLocationAndRotation(Base+Yaw.RotateVector(Paddle),Yaw);
                continue;
            }
            Wildlife[I*3+J+1]->SetWorldLocationAndRotation(Base+Yaw.RotateVector(FVector(T*(Boss?16:Giant?23:6),0,FMath::Max(0.f,T)*(Boss||Giant?10:5))),Yaw);
        }
    }
    CallingGuest=-1;
}
