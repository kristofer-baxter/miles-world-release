#include "Vale.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

namespace {
using FX=AValePawn::Sfx;
constexpr int CombatSampleRate=24000;

// Cache the waveform only. Each playback needs an independent procedural queue.
const TArray<int16>& SamplesFor(FX Which)
{
    static TMap<int,TArray<int16>> Cache;
    TArray<int16>& Out=Cache.FindOrAdd(int(Which));
    if(Out.Num())return Out;
    TArray<float> Mix;Mix.SetNumZeroed(CombatSampleRate*3);
    int End=0;
    FRandomStream Random(7919+int(Which));
    auto Layer=[&](double Start,double Duration,double From,double To,double Gain,double Noise=0.,double Attack=.006){
        int Offset=int(Start*CombatSampleRate),N=int(Duration*CombatSampleRate);
        End=FMath::Max(End,Offset+N);
        double Phase=0,Filter=0;
        for(int I=0;I<N;I++){
            double U=double(I)/N,T=double(I)/CombatSampleRate;
            double Hz=From+(To-From)*(1-FMath::Cube(1.-U));
            Phase+=2*PI*Hz/CombatSampleRate;
            Filter+=FMath::Min(1.,Hz*5/CombatSampleRate)*(Random.FRandRange(-1.f,1.f)-Filter);
            double Voice=(1-Noise)*FMath::Sin(Phase)+Noise*Filter*2;
            double Env=FMath::Min(T/Attack,1.)*FMath::Square(1-U)*FMath::Exp(-2.*U);
            Mix[Offset+I]+=float(Gain*Voice*Env);
        }
    };
    auto Spark=[&](double T,double F,double V,double D){
        Layer(T,D,F,F*.995,V);Layer(T,D*.46,F*2.63,F*2.58,V*.26);
        Layer(T,D*.28,4100,1200,V*.21,.95);
    };
    // A travelling band of turbulent air peaks just before contact.
    auto AirPass=[&](double Duration,double Peak,double High,double Gain){
        int N=int(Duration*CombatSampleRate);
        End=FMath::Max(End,N);
        double Low=0,HighCut=0;
        for(int I=0;I<N;I++){
            double T=double(I)/CombatSampleRate;
            double U=T<Peak?T/Peak:(Duration-T)/(Duration-Peak);
            double Band=High*(.16+.84*U);
            double White=Random.FRandRange(-1.f,1.f);
            HighCut+=(1.-FMath::Exp(-2*PI*Band/CombatSampleRate))*(White-HighCut);
            Low+=(1.-FMath::Exp(-.65*PI*Band/CombatSampleRate))*(White-Low);
            Mix[I]+=float((HighCut-Low)*Gain*U*U);
        }
    };
    switch(Which){
    case FX::Slash:AirPass(.235,.102,5200,1.24);AirPass(.19,.083,1350,1.18);break;
    case FX::Thrust:AirPass(.16,.081,3100,1.1);AirPass(.13,.065,780,1.35);break;
    case FX::Smash:AirPass(.36,.206,740,2.6);AirPass(.29,.17,220,2.1);break;
    case FX::Cut:Layer(0,.105,5200,1050,.49,1,.001);Layer(.009,.17,310,125,.37,.39,.002);break;
    case FX::Pierce:Layer(0,.067,3200,430,.54,.88,.001);Layer(.004,.19,352,108,.49,.24,.002);break;
    case FX::Thud:
        Layer(0,.085,1370,260,.51,.95,.001);Layer(.003,.35,142,62,.83,.13,.003);
        Layer(.013,.24,233,148,.39,.34,.005);Layer(.046,.31,88,45,.36,.22);break;
    case FX::ArrowHit:
        Layer(0,.09,3300,520,.6,.96,.001);Layer(.004,.16,286,142,.5,.2,.002);
        Layer(.025,.38,530,414,.17);Layer(.043,.28,483,426,.12);break;
    case FX::Timber:Layer(0,.16,720,570,.48,.36,.001);Layer(.008,.24,319,248,.49,.2,.002);
        Layer(.028,.12,2300,620,.32,.97,.001);break;
    case FX::Rock:Layer(0,.12,3600,860,.56,.96,.001);Layer(0,.096,1160,847,.31,.2,.001);
        for(int I=0;I<5;I++)Layer(.023+I*.026,.062,Random.FRandRange(1200.f,3100.f),780,.24-I*.035,.77,.001);
        break;
    case FX::Earth:Layer(0,.19,320,90,.69,.73,.002);Layer(.014,.28,1900,320,.39,1,.014);break;
    case FX::Metal:Spark(0,811,.33,.39);Spark(.005,1876,.21,.28);Layer(0,.09,4200,1300,.42,1,.001);break;
    case FX::Rustle:Layer(0,.18,3100,710,.38,1,.003);Layer(.04,.22,4300,850,.24,1,.022);break;
    case FX::Chop:Layer(0,.15,493,134,.51,.32,.001);Layer(.012,.11,2600,540,.37,1,.002);break;
    case FX::Dig:Layer(0,.24,1170,350,.55,1,.022);Layer(.014,.25,270,105,.31,.74);break;
    case FX::PickTap:Layer(0,.07,3800,1400,.4,.88,.001);Spark(.004,1512,.18,.19);break;
    case FX::TrapTick:
        // A spring settling against a small metal latch.
        Layer(0,.065,2100,890,.34,.65,.002);
        Layer(.004,.145,1070,980,.28,.12,.003);
        Layer(.093,.076,1330,540,.26,.42,.002);break;
    case FX::Total:break;
    case FX::TripleLoose:
        for(int I=0;I<3;I++){
            Layer(.043*I,.18,540+I*95,160+I*35,.36);
            Layer(.043*I+.01,.23,4800,900,.19,1);
        }
        break;
    case FX::Loose:Layer(0,.28,425,132,.51);Layer(.018,.42,3900,680,.24,1);break;
    case FX::Impact:Layer(0,.26,197,63,.74);Layer(0,.14,2900,610,.42,1);break;
    case FX::Guard:case FX::Clash:
        Spark(0,Which==FX::Guard?716:982,.37,.62);Spark(.023,1653,.18,.4);
        Layer(0,.22,2200,440,.42,1);Layer(.016,.25,174,86,.51);break;
    case FX::Hurt:Layer(0,.38,176,50,.7,.32);Layer(.06,.25,115,61,.4);break;
    case FX::Catch:Layer(0,.25,930,215,.51);Spark(.16,912,.44,.57);Spark(.245,1490,.31,.58);break;
    case FX::Summon:Layer(0,.51,160,890,.4,.24,.06);Spark(.18,1060,.31,.55);break;
    case FX::Bite:Layer(0,.2,1020,180,.54,.87);Layer(.049,.16,255,78,.5);break;
    case FX::Magic:Layer(0,.41,1190,120,.45,.18);Layer(.05,.48,2700,380,.36,1,.055);break;
    case FX::Ward:Layer(0,.55,165,510,.32);Spark(.086,761,.35,.82);break;
    case FX::Mend:Layer(0,.68,392,817,.25,.04,.09);Spark(.14,981,.29,.67);Spark(.27,1297,.21,.82);break;
    case FX::Ready:Spark(0,875,.35,.46);Spark(.11,1750,.28,.76);break;
    case FX::Level:
        // A launch, a shower of glassy blocks, then a warm landing under the halo.
        Layer(0,.63,315,3600,.38,.94,.16);Layer(0,.48,78,390,.38,.05,.06);
        for(int J=0;J<8;J++)Spark(.06+J*.053,540+J*67+J*J*12,.21,.46);
        Layer(.48,.88,146,58,.63);Spark(.48,658,.41,1.85);Spark(.49,989,.27,1.63);
        Spark(.52,1319,.21,1.79);Layer(.49,.87,4400,830,.27,1);
        for(int J=0;J<15;J++)Spark(.57+J*.085,Random.FRandRange(1280.f,2830.f),.12-J*.004,.57);
        break;
    }
    // Mono 24 kHz PCM. The generated air pass also works in source-only builds.
    if(Which==FX::Slash || Which==FX::Thrust || Which==FX::Smash){
        const TCHAR* Take=Which==FX::Slash?TEXT("Edge.pcm"):Which==FX::Thrust?TEXT("Point.pcm"):TEXT("Maul.pcm");
        TArray<uint8> Bytes;
        if(FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Foley")/Take)) && Bytes.Num()==24000){
            int Skip=Which==FX::Slash?1650:Which==FX::Thrust?580:0;
            for(int I=0;I<12000-Skip;I++){
                int16 Sample;
                FMemory::Memcpy(&Sample,Bytes.GetData()+2*(I+Skip),2);
                Mix[I]+=Sample/24576.f;
            }
            End=FMath::Max(End,12000-Skip);
        }
    }
    Out.Reserve(End);
    for(int I=0;I<End;I++)Out.Add(int16(24600*FMath::Tanh(Mix[I]*1.38f)));
    return Out;
}
}

void AValePawn::SwingAudio(int Tool,float Volume)
{
    using namespace Vale;
    if(Tool==Blade || Tool==Lance || Tool==Hammer)
        Effect(Tool==Blade?Sfx::Slash:Tool==Hammer?Sfx::Smash:Sfx::Thrust,Volume);
    else if(Tool==Bow || Tool==Volley)Effect(Tool==Volley?Sfx::TripleLoose:Sfx::Loose,Volume);
}

// Air denotes a body hit. A miss never calls this function.
void AValePawn::ContactAudio(int Tool,int HitBlock,float Volume)
{
    using namespace Vale;
    LastSurface=HitBlock;
    Sfx Hit=Tool==Staff?Sfx::Pierce:Tool==Hammer?Sfx::Thud:Tool==Blade?Sfx::Cut:Tool==Lance?Sfx::Pierce:
        Tool==Bow || Tool==Volley?Sfx::ArrowHit:Tool==Pick?Sfx::PickTap:
        Tool==Axe?Sfx::Chop:Tool==Spade?Sfx::Dig:Sfx::Impact;
    if(HitBlock==Air){Effect(Hit,Volume);return;}
    Sfx Material=Sfx::Rock;
    switch(HitBlock){
    case Cedar:case Birch:case Boards:case Practice:case Chest:case Table:case Chair:case Shelf:Material=Sfx::Timber;break;
    case Meadow:case Loam:case Sand:case Clay:case Snow:case Bed:case BedEnd:Material=Sfx::Earth;break;
    case Water:case Needles:Material=Sfx::Rustle;break;
    case Copper:case Gold:case Lantern:case Wire:case Rotor:case Ram:case Spikes:case LaserBlock:Material=Sfx::Metal;break;
    }
    if(Tool<GearCount)Effect(Hit,Volume*(Tool==Hammer?.88f:.54f));
    Effect(Material,Volume*.78f);
}

void AValePawn::Effect(Sfx Which,float Volume)
{
    if(Which==Sfx::Clash){
        if(NextClash>MachineClock)return;
        NextClash=MachineClock+.09;
    }
    const auto& PCM=SamplesFor(Which);
    if(Test && (FParse::Param(FCommandLine::Get(),TEXT("ValeArmory")) || FParse::Param(FCommandLine::Get(),TEXT("ValeBlows")))){
        UE_LOG(LogTemp,Display,TEXT("ARMORY sound %d %d %.2f"),TestPhase,int(Which),Volume);
        FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)PCM.GetData(),PCM.Num()*2),
            *(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Attack-%02d.pcm"),int(Which))));
        return;
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(CombatSampleRate);Wave->NumChannels=1;Wave->Duration=float(PCM.Num())/CombatSampleRate;
    Wave->QueueAudio((const uint8*)PCM.GetData(),PCM.Num()*2);
    if(Celebration>0 && Which!=Sfx::Level)Volume*=.48f;
    UGameplayStatics::PlaySound2D(this,Wave,.76f*Volume,Which==Sfx::Level?1.f:FMath::FRandRange(.96f,1.04f));
}
