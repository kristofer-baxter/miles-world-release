#include "Vale.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"

const Vale::Siege Vale::Trials[8]={
    {TEXT("Fort at dusk"),TEXT("Mixed undead"),1800,5,60,0,5},
    {TEXT("First watch"),TEXT("Bog zombies"),120,2,30,10,3},
    {TEXT("Quick as night"),TEXT("Night darts"),60,3,35,14,5},
    {TEXT("Fuse canyon"),TEXT("Exploding cinder pods"),180,4,40,12,4},
    {TEXT("Winter siege"),TEXT("Rime witches"),300,3,60,13,4},
    {TEXT("Heavy metal"),TEXT("Iron husks"),420,4,50,16,5},
    {TEXT("Giant country"),TEXT("Grave titans"),600,4,60,11,4},
    {TEXT("Howl at midnight"),TEXT("Mixed horde + Moonstep"),900,6,60,0,5}
};

void AValePawn::StartRun(int Id)
{
    Save();
    if(Dirty && !Test){SaveIssue=TEXT("Could not save. Try again.");return;}
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,
        Id<0?FString():FString::Printf(TEXT("ValeSeed=%d?ValeRun=%d"),81042+Id*771,Id));
}

void AValePawn::StageMenu(APlayerController* PC)
{
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    bool List=Menu==12,Title=Menu==11;
    int Nearby=Title?NearbyCount():0;
    int N=List?9:Title?6+Nearby:Menu==14?(Visiting?3:5):3;
    float Y0=Title?165:List?81:92,Pitch=Title?62:List?41:65;
    int W,H;PC->GetViewportSize(W,H);
    Vale::Layout L(W,H);float X,Y;
    int Over=-1;
    if(Pointer(PC,X,Y)){
        X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S-Y0;
        if(X>=(Title?-202:List?-454:119) && X<(Title?202:List?454:489) && Y>=0 && Y<(Title?6:N)*Pitch && FMath::Fmod(Y,Pitch)<Pitch-5)Over=int(Y/Pitch);
        if(Title && X>=244 && X<594 && Y>=34 && Y<34+Nearby*58 && FMath::Fmod(Y-34,58.f)<53)Over=6+int((Y-34)/58);
    }
    if(Over>=0 && Over!=Hover)Choice=Over;
    Hover=Over;
    Choice=(Choice+N+Press(EKeys::Down)-Press(EKeys::Up))%N;
    if(Nearby && Choice<6 && Press(EKeys::Right))Choice=6+FMath::Min(Choice,Nearby-1);
    else if(Title && Choice>=6 && Press(EKeys::Left))Choice-=6;
    if(Press(EKeys::Escape)){
        if(Menu==14)Open(0);
        else if(List)Open(11);
        else if(Menu==13)StartRun(-1);
        return;
    }
    int I=Press(EKeys::Enter)?Choice:Press(EKeys::LeftMouseButton)?Over:-1;
    if(I<0)return;
    if(List){if(I==8)Open(11);else StartRun(I);return;}
    if(Title){
        if(I>=6){VisitCamp(I-6);return;}
        if(I==0)Open(0);
        if(I==1 || I==2){FromTitle=true;Open(3);NewSeedPage=I==2;}
        if(I==3)Open(12);
        if(I==4)CampScreen();
        if(I==5){Save();if(!Dirty)FPlatformMisc::RequestExit(false);else SaveIssue=TEXT("Could not save. Try again.");}
        return;
    }
    if(Menu==14 && I==0){Open(0);return;}
    if(Menu==14 && I==1){CampScreen();return;}
    I-=Menu==14?2:0;
    if(Menu==13 && Visiting && I==0){CampAction(Request::Again,FIntVector::ZeroValue,0);return;}
    if(Visiting && Menu==14)I++;
    if(I==0)StartRun(SiegeId);
    if(I==1)StartRun(-1);
    if(I==2)FPlatformMisc::RequestExit(false);
}

void AValePawn::FinishRun(bool Victory)
{
    if(Menu==13)return;
    Won=Victory;Open(13);
    Sound(Victory,Victory?Vale::Gold:Vale::Granite);
}

void AValePawn::CountdownCue(int Number)
{
#if MILES_SOURCE_EDITION
    Sound(true,Vale::Copper);
#else
    // Ten one-second slots in descending order, 24 kHz mono signed PCM16.
    constexpr int Rate=24000, Stride=Rate*sizeof(int16);
    if(CountdownPCM.IsEmpty()){
        if(!FFileHelper::LoadFileToArray(CountdownPCM,*(FPaths::ProjectContentDir()/TEXT("Voices/Countdown.pcm"))) ||
           CountdownPCM.Num()!=10*Stride){
            UE_LOG(LogTemp,Warning,TEXT("Missing or incomplete challenge countdown audio"));
            return;
        }
    }
    if(CountdownPCM.Num()!=10*Stride)return;
    if(IsValid(CountdownVoice))CountdownVoice->Stop();
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);
    Wave->NumChannels=1;
    Wave->Duration=1.f;
    Wave->QueueAudio(CountdownPCM.GetData()+(10-Number)*Stride,Stride);
    CountdownVoice=UGameplayStatics::SpawnSound2D(this,Wave,.85f);
    if(Test)UE_LOG(LogTemp,Display,TEXT("COUNTDOWN number=%d playing=%d"),Number,IsValid(CountdownVoice));
#endif
}

void AValePawn::UpdateTeam(int Count,int Mask)
{
    ActiveMask=Mask;
    DownMask&=Mask;
    SiegePlayers=Count;
    for(int I=38;I<44 && I<Herd.Num();I++){
        auto& Enemy=Herd[I];
        if(Enemy.SiegeBoost==SiegeBoost())continue;
        int OldMax=Enemy.MaxHealth();
        Enemy.SiegeBoost=SiegeBoost();
        if(Enemy.Health>0)Enemy.Health=FMath::Max(1,FMath::RoundToInt32(double(Enemy.Health)*Enemy.MaxHealth()/OldMax));
    }
}

FVector AValePawn::ScoutStart(int Id) const
{
    if(!Id)return Fort;
    for(int Ring=2;Ring<=5;Ring++){
        FVector Offset=FRotator(0,45*((Id-1)*2+(Id>4)),0).Vector()*Ring;
        for(int Z:{0,1,-1,2,-2}){
            FVector V=Fort+Offset+FVector(0,0,Z);
            if(!Overlap(V) && Overlap(V-FVector(0,0,.15)))return V;
        }
    }
    return Fort;
}

void AValePawn::CreditHit(int Id,int Dealt,bool Trap)
{
    if(SiegeId<0 || Visiting || Id<38 || Id>43 || Dealt<=0 || Herd[Id].Health<=0)return;
    FortDamage+=FMath::Min(Dealt,Herd[Id].Health);
    int& Mask=Contributors[Id-38];
    if(Trap){if(++FortTraps==1)Tell(TEXT("First trap hit!"),1.f);}
    else Mask|=1<<ActingScout;
    if(Dealt>=Herd[Id].Health){
        ++FortKills;
        FortAssists+=FMath::Max(0,int(FMath::CountBits64(uint64(Mask)))-(Trap?0:1));
        Mask=0;
    }
}

void AValePawn::StartWave(int Wave)
{
    if(FallenScout()){
        Data->Feet=ScoutStart(ScoutId);
        while(Overlap(Data->Feet) && Data->Feet.Z<Vale::Height)Data->Feet.Z++;
        Health=100;Grace=4;Speed=FVector::ZeroVector;
        SetActorLocation(Data->Feet*100);
    }
    DownMask=0;
    AidWait=0;Patches=2;RepairWait=0;BreachLeft=0;
    RaidSide=(WorldSeed+Wave*3)&3;
    WaveNo=Wave;RoundTime=Vale::Trials[SiegeId].Seconds;RallyTime=1.25f;
    if(IsValid(CountdownVoice))CountdownVoice->Stop();
    WarHorn();
    Sound(false,Vale::Copper);
    Tell(FString::Printf(TEXT("Wave %d of %d    /    %s"),WaveNo,Vale::Trials[SiegeId].Waves,Vale::Trials[SiegeId].Detail),3);
}

void AValePawn::SiegeTick(float Seconds)
{
    const auto& Rules=Vale::Trials[SiegeId];
    AidWait=FMath::Max(0.f,AidWait-Seconds);
    HeartFlash=FMath::Max(0.f,HeartFlash-Seconds);
    RepairWait=FMath::Max(0.f,RepairWait-Seconds);
    BreachLeft=FMath::Max(0.f,BreachLeft-Seconds);
    if(HeartHP<=0){FinishRun(false);return;}
    if(!FallenScout() && FVector::Dist(Data->Feet,Fort)>32)FallInSiege();
    if(!(ActiveMask & ~DownMask)){FinishRun(false);return;}
    int PreviousSecond=FMath::CeilToInt(RoundTime);
    RoundTime-=Seconds;
    if(RoundTime>0){
        int Number=FMath::CeilToInt(RoundTime);
        if(Number<=10 && Number!=PreviousSecond)CountdownCue(Number);
        return;
    }
    if(IsValid(CountdownVoice))CountdownVoice->Stop();
    if(WaveNo>=Rules.Waves){FinishRun(true);return;}
    StartWave(WaveNo+1);
    for(int I=38;I<44;I++){
        Stow(I);Herd[I].Wait=Pincer() && I<43?(I==38?0.f:I==41?.12f:.32f):(I-38)*.42f;
    }
}
