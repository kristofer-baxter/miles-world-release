#include "Vale.h"
#include "HAL/PlatformProcess.h"

void AValePawn::CloseTV()
{
    if(TVProcess.IsValid()){
        if(FPlatformProcess::IsProcRunning(TVProcess))FPlatformProcess::TerminateProc(TVProcess,true);
        FPlatformProcess::CloseProc(TVProcess);
        TVProcess=FProcHandle();
    }
    FPlatformProcess::ClosePipe(TVRead,TVWrite);
    TVRead=TVWrite=nullptr;
    TVBuffer.Empty();TVPin.Empty();TVEntering=false;TVBusy=false;TVSending=false;
}

void AValePawn::LaunchTV(const FString& Action)
{
    CloseTV();
#if MILES_SOURCE_EDITION
    TVStatus=TEXT("Streaming is unavailable in the source edition.");
#else
    if(Action==TEXT("scan")){
        TVNames.Reset();TVHosts.Reset();TVPaired.Empty();
        TVStatus=TEXT("Looking for Apple TVs on your network...");
    }else TVStatus=TEXT("Connecting to Apple TV...");
    MapStream=Action==TEXT("map");
    TVSending=MapStream || Action==TEXT("stream");
    if(MapStream){NextMap=0;TVMap();}
    TVBusy=true;
    const FString Dir=FPlatformProperties::RequiresCookedData()
        ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Cast"))
        : FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"))/TEXT("MilesBuild/NativeTV");
    void *Out=nullptr,*In=nullptr;
    if(FPlatformProcess::CreatePipe(TVRead,Out) && FPlatformProcess::CreatePipe(In,TVWrite,true)){
        FString Args=FString::Printf(TEXT("%u %s"),FPlatformProcess::GetCurrentProcessId(),*Action);
        TVProcess=FPlatformProcess::CreateProc(*(Dir/TEXT("WorldTV.exe")),*Args,false,true,true,nullptr,0,*Dir,Out,In);
    }
    FPlatformProcess::ClosePipe(In,Out);
    if(!TVProcess.IsValid()){CloseTV();TVStatus=TEXT("TV helper unavailable. Reinstall Miles' World.");}
#endif
}

void AValePawn::PollTV()
{
    if(!TVProcess.IsValid())return;
    bool Running=FPlatformProcess::IsProcRunning(TVProcess);
    TVBuffer+=FPlatformProcess::ReadPipe(TVRead);
    FString Line,Rest;
    while(TVBuffer.Split(TEXT("\n"),&Line,&Rest)){
        TVBuffer=Rest;
        Line.TrimEndInline();
        FString Key,Value;
        if(!Line.Split(TEXT(":"),&Key,&Value))continue;
        if(Key==TEXT("TV")){
            FString Host,Name;
            if(Value.Split(TEXT(":"),&Host,&Name) && TVNames.Num()<4 && !TVHosts.Contains(Host)){
                TVNames.Add(Name.Left(28));TVHosts.Add(Host);
            }
        }
        if(Key==TEXT("PAIRED"))TVPaired=Value.Left(28);
        if(Key==TEXT("STATUS"))TVStatus=Value.Left(64);
        if(Key==TEXT("PIN")){TVEntering=true;TVPin=TEXT("0000");Choice=0;Hover=-1;}
    }
    if(!Running){
        int32 Result=-1;
        FPlatformProcess::GetProcReturnCode(TVProcess,&Result);
        if(Result!=0)TVStatus=TEXT("Check AirPlay and Wi-Fi, then try again.");
        CloseTV();if(Menu==15){Choice=0;Hover=-1;}
    }
}

TArray<FString> AValePawn::TVRows() const
{
    TArray<FString> Rows;
    if(TVEntering){
        for(int I=0;I<4;I++)Rows.Add(FString::Printf(TEXT("Digit %d              <    %c    >"),I+1,TVPin[I]));
        Rows.Add(TEXT("Confirm code"));
    }else if(TVSending)Rows.Add(TEXT("Stop streaming"));
    else if(!TVBusy){
        if(!TVPaired.IsEmpty()){
            Rows.Add(TEXT("Stream to  ")+TVPaired);
            Rows.Add(TEXT("Stream with party map"));
        }
        for(const auto& Name:TVNames)Rows.Add(TEXT("Pair with  ")+Name);
        Rows.Add(TEXT("Search again"));
    }
    Rows.Add(TVBusy&&!TVSending?TEXT("Cancel"):TEXT("Back to settings"));
    return Rows;
}

void AValePawn::TVMenu(APlayerController* PC)
{
    auto Press=[this,PC](FKey Key){return PadPress.Contains(Key)||PC->WasInputKeyJustPressed(Key);};
    int N=TVRows().Num(),W,H;
    PC->GetViewportSize(W,H);
    Vale::Layout L(W,H);float X=0,Y=0;
    int Over=-1;
    if(Pointer(PC,X,Y)){
        X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S-TVRowTop(N);
        if(FMath::Abs(X)<265 && Y>=0 && Y<N*50 && FMath::Fmod(Y,50.f)<43)Over=int(Y/50);
    }
    if(Over>=0 && Over!=Hover)Choice=Over;
    Hover=Over;
    Choice=(Choice+N+Press(EKeys::Down)-Press(EKeys::Up))%N;
    bool Click=Press(EKeys::LeftMouseButton);
    int Pick=Click?Over:Press(EKeys::Enter)?Choice:-1;
    if(Press(EKeys::Escape)||Pick==N-1){
        if(!TVSending)CloseTV();
        Open(5);OptionsPage=true;Choice=8;return;
    }
    if(TVEntering){
        static const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        static const FKey Num[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
        if(Press(EKeys::BackSpace))Choice=FMath::Max(0,Choice-1);
        for(int I=0;I<10;I++)if(Press(Digits[I])||Press(Num[I])){
            if(Choice>=4)Choice=0;
            TVPin[Choice++]=TCHAR('0'+I);return;
        }
        if(Click && Over>=0)Choice=Over;
        if(Choice<4){
            int D=Press(EKeys::Right)-Press(EKeys::Left);
            if(Click && Over>=0)D=X<0?-1:1;
            TVPin[Choice]=TCHAR('0'+(TVPin[Choice]-'0'+10+D)%10);
            if(Press(EKeys::Enter))Choice++;
        }else if(Pick==4){
            FPlatformProcess::WritePipe(TVWrite,TVPin);
            TVPin.Empty();TVEntering=false;TVStatus=TEXT("Checking code...");Choice=0;
        }
        return;
    }
    if(Pick<0)return;
    if(TVSending){
        FPlatformProcess::WritePipe(TVWrite,TEXT("stop"));
        TVStatus=TEXT("Stopping stream...");return;
    }
    if(TVBusy)return;
    if(!TVPaired.IsEmpty() && Pick==0)LaunchTV(TEXT("stream"));
    else if(!TVPaired.IsEmpty() && Pick==1)LaunchTV(TEXT("map"));
    else{
        int Id=Pick-(TVPaired.IsEmpty()?0:2);
        LaunchTV(TVHosts.IsValidIndex(Id)?FString(TEXT("pair "))+TVHosts[Id]:FString(TEXT("scan")));
    }
    Choice=0;Hover=-1;
}


