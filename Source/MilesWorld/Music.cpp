#include "Vale.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"

// Generate an original stereo score one bar ahead. The tail carries notes
// across buffer boundaries, including the echo of the final note in a bar.
void AValePawn::ComposeBar()
{
    constexpr int Rate=24000;
    int Beat=Rate*60/(63+WorldSeed%12), Frames=4*Beat;
    if(!Tail.Num())Tail.SetNumZeroed(Frames*6);
    auto Note=[&](int Midi,double Offset,double Volume,double Pan,bool Pad)
    {
        int Start=FMath::RoundToInt(Beat*Offset);
        double Freq=440.*FMath::Pow(2.,(Midi-69)/12.);
        int Length=Pad?Beat*7:Beat*4;
        for(int Harm=1;Harm<=3;Harm++)
        {
            double Angle=2.*PI*Freq*(Harm==3 && Pad?1.003:double(Harm))/Rate;
            double Step=2.*FMath::Cos(Angle),A=0,B=FMath::Sin(Angle);
            float Gain=Volume*(Harm==1?1.f:Harm==2?.18f:Pad?.33f:.08f);
            float Decay=FMath::Exp(-1.f/(Rate*(Pad?2.8f:.88f/Harm)));
            for(int J=0;J<Length;J++)
            {
                float V=float(A)*Gain*FMath::Min(1.f,J/(Pad?19000.f:450.f))*FMath::Min(1.f,(Length-J)/12000.f);
                int K=(Start+J)*2;
                Tail[K]+=V*(1-Pan); Tail[K+1]+=V*(1+Pan);
                if(!Pad){Tail[K+Beat]+=V*.18f;Tail[K+Beat+1]+=V*.14f;}
                double Next=Step*B-A;A=B;B=Next;Gain*=Decay;
            }
        }
    };
    int Root=45+(WorldSeed/7)%8;
    const int Scale[]={0,2,4,7,9};
    int Chord=(Measure%4==0)?0:Composer.RandRange(0,4);
    int Base=Root+Scale[Chord];
    Note(Base-12,0,.17,0,true);
    Note(Base,0,.115,-.31,true);
    Note(Base+7,.15,.09,.32,true);
    for(int I=0;I<4;I++)
    {
        if(I && Composer.FRand()<.49f)continue;
        int Tone=I?Composer.RandRange(0,4):Chord;
        Note(Root+12+Scale[Tone]+(Composer.FRand()<.2f?12:0),I+(I && Composer.FRand()<.26f?.5:0),
            Composer.FRandRange(.105f,.17f),Composer.FRandRange(-.42f,.42f),false);
    }
    TArray<int16> PCM;
    PCM.SetNumUninitialized(Frames*2);
    for(int I=0;I<Frames*2;I++)PCM[I]=int16(30000*FMath::Clamp(Tail[I],-1.f,1.f));
    StreamMusic->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    FMemory::Memmove(Tail.GetData(),Tail.GetData()+Frames*2,Frames*4*sizeof(float));
    FMemory::Memzero(Tail.GetData()+Frames*4,Frames*2*sizeof(float));
    if(Test)UE_LOG(LogTemp,Display,TEXT("MUSIC seed=%d bar=%d frames=%d crc=%u"),WorldSeed,Measure,Frames,FCrc::MemCrc32(PCM.GetData(),PCM.Num()*2));
    Measure++;
}

void AValePawn::ScoreTick()
{
    if(!StreamMusic || Data->Muted)return;
    USoundWave* Song=Data->Classic && LakeSong?LakeSong.Get():StreamMusic.Get();
    if(Song==StreamMusic && StreamMusic->GetAvailableAudioByteCount()<24000*4*3)ComposeBar();
    if(Music->Sound!=Song){Music->Stop();Music->SetSound(Song);}
    float Level=(Song==StreamMusic?.32f:.19f)*(Menu==11?.46f:1.f);
    if(!FMath::IsNearlyEqual(Music->VolumeMultiplier,Level))Music->SetVolumeMultiplier(Level);
    if(!Music->IsPlaying())Music->FadeIn(1.25f,1.f);
}

void AValePawn::ToggleMusic()
{
    Data->Muted=!Data->Muted;
    if(Data->Muted)Music->FadeOut(.4f,0.f);
    else {Music->Stop();ScoreTick();}
    Tell(Data->Muted?TEXT("Music off"):Data->Classic?TEXT("Lantern Lake"):TEXT("Seed music on"));
    Dirty=true;
}
