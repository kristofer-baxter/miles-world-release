#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace Scout
{
struct Example
{
    const TCHAR* Words;
    int Hat, Jacket, Trim, Pack;
};

// Tiny training corpus for a multinomial naive Bayes classifier over outfit themes.
// Additional examples can share a hat, color or accessory without changing the model.
static constexpr Example Samples[]={
    {TEXT("forest ranger leaf scout explorer green moss woods tree archer camp"),0,1,0,1},
    {TEXT("mountain hike grass green nature trail hunter guide backpack"),0,1,4,1},
    {TEXT("space moon star astronaut rocket space pilot blue white explorer galaxy"),1,4,2,2},
    {TEXT("robot metal space mech engineer cyber future silver alien tech"),1,6,5,2},
    {TEXT("cat fox orange red animal cute ears pet tiger kitten wild"),2,0,3,3},
    {TEXT("snow cat ice arctic wolf bear blue white winter frost fox"),2,4,5,3},
    {TEXT("king queen royal gold prince princess crown castle knight hero"),3,7,3,0},
    {TEXT("magic gem royal wizard fairy purple star gold palace queen"),3,7,8,3},
    {TEXT("pirate ocean sea sailor island ship captain blue shark water"),4,2,4,1},
    {TEXT("lava fire dragon flame red ninja pirate dark black knight warrior"),4,9,0,2}
};

static FColor Pigment(uint32 C)
{
    FColor D=FLinearColor::FromSRGBColor(FColor(C>>16,C>>8,C)).ToFColor(false);
    D.A=36;
    return D;
}
}

void AValePawn::Generate(const FString& Text)
{
    using namespace Scout;
    TArray<FString> Tokens;
    Text.ParseIntoArrayWS(Tokens);
    TSet<FString> Vocab;
    TMap<FString,int> Freq[5];
    int Totals[5]={};
    for(auto& S:Samples)
    {
        TArray<FString> Words;
        FString(S.Words).ParseIntoArrayWS(Words);
        for(auto& W:Words){Vocab.Add(W);Freq[S.Hat].FindOrAdd(W)++;Totals[S.Hat]++;}
    }
    double Best=-1.e9;
    int Hat=0;
    for(int I=0;I<5;I++)
    {
        double Score=FMath::FRand()*.06;
        for(auto& W:Tokens)if(Vocab.Contains(W))
            Score+=FMath::Loge((1.+Freq[I].FindRef(W))/(Vocab.Num()+Totals[I]));
        if(Score>Best){ Best=Score; Hat=I; }
    }
    auto& S=Samples[Hat*2+FMath::RandRange(0,1)];
    Data->Style={Hat,S.Jacket,S.Trim,FMath::RandRange(0,9),S.Pack};
    static const TCHAR* Colors[]={TEXT("orange"),TEXT("green"),TEXT("blue"),TEXT("gold"),TEXT("white"),TEXT("cyan"),TEXT("silver"),TEXT("purple"),TEXT("pink"),TEXT("black")};
    int Matches=0;
    for(auto& Word:Tokens)
    {
        int C=Word==TEXT("red")?0:Word==TEXT("yellow")?3:-1;
        for(int I=0;I<10;I++)if(Word==Colors[I])C=I;
        if(C>=0 && Matches<2)Data->Style[1+Matches++]=C;
    }
    if(Data->Style[1]==Data->Style[2])Data->Style[2]=(Data->Style[1]+4)%10;
    Character();
}

void AValePawn::Character(int Remote)
{
    using namespace Scout;
    Vale::Mesh Model;
    auto& S=Data->Style;
    static constexpr uint32 Colors[]={0xff6236,0x30ad74,0x287be8,0xffbf32,0xfff1d3,0x44eee2,0x929fc1,0x9850dc,0xfd619d,0x26223a};
    static constexpr uint32 Skins[]={0xffd8b0,0xeaa878,0xc78355,0x995639,0x623729,0x5bdae1,0x92cc6e,0xc29af8,0xe2975c,0x7885a6};
    uint32 Coat=Colors[S[1]],Trim=Colors[S[2]],Skin=Skins[S[3]],Dark=0x202039,Boot=0x392a35,Light=0xfff2da;
    auto Block=[&](double X,double Y,double Z,double A,double B,double C,uint32 Color){
        Model.Box(FVector(X,Y,Z),FVector(A,B,C)*.5,Pigment(Color));
    };
    // The scout faces local +X. All parts use axis-aligned cuboids.
    for(int D:{-1,1})
    {
        Block(0,D*12,26,22,21,44,0x364363);
        Block(3,D*12,9,30,22,18,Boot);
        Block(4,D*12,4,31,23,5,Trim);
        Block(0,D*34,78,23,18,43,Coat);
        Block(0,D*34,62,25,19,9,Trim);
        Block(1,D*34,52,21,17,13,Skin);
        Block(0,D*34,48,22,18,8,Boot);
    }
    Block(0,0,75,29,49,60,Coat);
    Block(0,0,51,31,51,10,Boot);
    Block(17,0,51,5,12,8,0xf4a832);
    Block(15,0,76,3,3,40,Dark);
    Block(16,13,81,4,13,11,Trim);
    Block(0,0,103,37,55,14,Trim);
    Block(20,-14,95,6,12,21,Trim);
    Block(0,0,135,51,57,50,Skin);
    Block(-19,0,140,19,60,49,Dark);
    Block(1,0,155,56,59,14,Dark);
    Block(26,-17,148,4,12,11,Dark);
    for(int D:{-1,1})
    {
        Block(26,12*D,134,3,9,12,Dark);
        Block(28,12*D+1,137,2,4,4,Light);
        Block(26,19*D,125,2,8,4,0xf7866d);
    }
    Block(26,0,120,3,9,3,Boot);
    if(Own(Vale::Helm))
    {
        Block(0,0,159,65,73,18,0x285478);
        Block(0,0,151,67,75,5,0xffbd48);
        Block(34,0,155,6,12,12,0x49ebdb);
        for(int D:{-1,1})Block(0,D*34,134,47,7,32,0x508aa7);
    }
    else switch(S[0])
    {
    case 0:
        Block(3,0,158,78,80,6,0xd48942);
        Block(-2,0,168,54,57,17,0xffbd63);
        Block(-2,0,164,56,59,6,Coat);
        Block(-4,24,178,9,8,18,Trim);
        break;
    case 1:
        Block(0,0,161,64,68,17,Coat);
        Block(30,0,140,8,61,28,Dark);
        Block(35,0,140,3,49,15,0x44eee2);
        for(int D:{-1,1})Block(0,D*32,139,32,13,34,Trim);
        Block(-12,31,171,4,4,23,Dark);Block(-12,31,186,9,9,9,Trim);
        break;
    case 2:
        Block(0,0,158,58,64,16,Coat);
        for(int D:{-1,1})
        {
            Block(0,D*24,173,17,15,21,Coat);
            Block(10,D*24,174,4,8,11,Trim);
            Block(0,D*29,136,44,8,37,Coat);
        }
        break;
    case 3:
        Block(0,0,162,59,66,12,0xffba31);
        for(int D=-1;D<=1;D++)Block(23,D*24,173,13,13,D?17:25,0xffba31);
        Block(31,0,165,6,9,10,Trim);
        break;
    default:
        Block(0,0,158,60,68,15,Coat);
        Block(0,0,168,51,57,10,Trim);
        Block(29,-12,134,5,17,16,Dark);
        Block(-32,28,149,18,12,15,Coat);
        break;
    }
    if(S[4]==1)
    {
        Block(-23,0,77,21,43,41,Boot);
        Block(-34,0,77,5,34,25,Coat);
        Block(-24,0,99,20,53,13,Trim);
    }
    if(S[4]==2)for(int D:{-1,1})
    {
        Block(-26,D*13,78,23,20,47,0x667794);
        Block(-26,D*13,54,19,16,10,Trim);
    }
    if(S[4]==3)for(int D:{-1,1})for(int I=0;I<4;I++)
        Block(-23-I*3,D*(20+I*11),78+I*9,10,12,47-I*6,I%2?Trim:Light);
    if(Remote<0 && Own(Vale::Vest))
    {
        Block(0,0,81,37,55,46,0x255176);
        Block(20,0,91,5,53,18,0x548ba9);
        Block(24,0,87,5,15,15,0xffbd48);
        Block(27,0,87,3,9,9,0x44eed2);
        for(int D:{-1,1})Block(0,D*36,96,32,23,20,0x548ba9);
    }
    if(Remote<0 && Own(Vale::Boots))for(int D:{-1,1})
    {
        Block(3,D*12,11,33,23,22,0x255176);
        Block(0,D*12,23,27,23,6,0xffbd48);
    }
    if(Remote>=0){Rig(9+Remote,Scouts[Remote],Model);return;}
    Rig(0,Explorer,Model);
    Dirty=true;
}
