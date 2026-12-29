#include "Vale.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Interfaces/IHttpRequest.h"
#include "Serialization/JsonSerializer.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"
#include "Containers/Ticker.h"

namespace VillagerAudio
{
    void Say(AValePawn* Pawn)
    {
        if(!Pawn->LiveVoices)return;
        if(!Pawn->VoicePort){Pawn->VoicePending=Pawn->RequestId;return;}
        const FString& Key=Pawn->VoiceKey;
        int Port=Pawn->VoicePort;
        if(Key.Len()!=64 || Port<1024 || Port>65535 || Pawn->Neighbor<0 || Pawn->Neighbor>=8)return;
        auto Req=FHttpModule::Get().CreateRequest();
        Req->SetURL(FString::Printf(TEXT("http://127.0.0.1:%d/speak"),Port));
        Req->SetVerb(TEXT("POST"));
        Req->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Key);
        Req->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
        Req->SetTimeout(60);
        auto Data=MakeShared<FJsonObject>();
        Data->SetNumberField(TEXT("speaker"),Pawn->Neighbor);
        Data->SetStringField(TEXT("text"),Pawn->Answer);
        FString Body;
        FJsonSerializer::Serialize(Data,TJsonWriterFactory<>::Create(&Body));
        Req->SetContentAsString(Body);
        // The GPU may generate slower than real time. Play one complete line without gaps.
        const double Start=FPlatformTime::Seconds();
        Req->OnProcessRequestComplete().BindWeakLambda(Pawn,
            [Pawn,Serial=Pawn->RequestId,Start,Session=Key](FHttpRequestPtr,FHttpResponsePtr Response,bool Ok){
                if(Session!=Pawn->VoiceKey || Pawn->RequestId!=Serial || Pawn->Menu!=7)return;
                if(!Ok || !Response || Response->GetResponseCode()!=200)return;
                const auto& Bytes=Response->GetContent();
                if(Bytes.Num()<6 || Bytes.Num()>96000*24+4 || Bytes.Num()%2 || FMemory::Memcmp(Bytes.GetData(),"MWV1",4))return;
                auto* Wave=NewObject<USoundWaveProcedural>();
                Wave->SetSampleRate(48000);Wave->NumChannels=1;Wave->Duration=(Bytes.Num()-4)/96000.f;
                Wave->QueueAudio(Bytes.GetData()+4,Bytes.Num()-4);
                if(IsValid(Pawn->Speech))Pawn->Speech->Stop();
                Pawn->Speech=UGameplayStatics::SpawnSound2D(Pawn,Wave,.86f);
                if(!IsValid(Pawn->Speech))return;
                UE_LOG(LogTemp,Display,TEXT("VOX speaker=%d playback=%.3fs playing=%d"),Pawn->Neighbor,FPlatformTime::Seconds()-Start,int(Pawn->Speech->IsPlaying()));
                FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                    [Weak=TWeakObjectPtr<AValePawn>(Pawn),Serial,Clip=TWeakObjectPtr<UAudioComponent>(Pawn->Speech.Get()),
                     Sound=TWeakObjectPtr<USoundWaveProcedural>(Wave),Start](float){
                        if(!Clip.IsValid() || !Sound.IsValid() || !Clip->IsPlaying())return false;
                        if(!Weak.IsValid() || Weak->RequestId!=Serial || Weak->Menu!=7){Clip->Stop();return false;}
                        if(Sound->GetAvailableAudioByteCount()>0)return true;
                        Clip->StopDelayed(.15f);
                        UE_LOG(LogTemp,Display,TEXT("VOX drained in %.3fs"),FPlatformTime::Seconds()-Start);
                        return false;
                    }),.05f);
            });
        Req->ProcessRequest();
    }
}


void AValePawn::StopBrain()
{
    RequestId++;
    if(Brain.IsValid()){
        if(FPlatformProcess::IsProcRunning(Brain))FPlatformProcess::TerminateProc(Brain);
        FPlatformProcess::CloseProc(Brain);
    }
}

void AValePawn::Ask()
{
    if(Waiting || InputLine.TrimStartAndEnd().IsEmpty() || Neighbor<0)return;
#if MILES_SOURCE_EDITION
    Question=InputLine;InputLine.Empty();SaveIssue.Empty();
    if(Accord(Neighbor/2,Question)){
        Answer=SaveIssue;SaveIssue.Empty();
    }else if(Question.Contains(TEXT("trade"))){
        Answer=FString(TEXT("Our offer today is "))+Offer(Neighbor/2)+TEXT(". Choose Trade below.");
    }else{
        Answer=FString(TEXT("I work here as a "))+Career(Neighbor)+TEXT(". Ask about trade or type make peace to request a treaty.");
    }
#else
    if(LiveVoices && !VoiceProcess.IsValid())VoiceStart();
    if(!Brain.IsValid() || !FPlatformProcess::IsProcRunning(Brain)){
        StopBrain();
        FString Dir=FPlatformProperties::RequiresCookedData()
            ? FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Model"))
            : FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"))/TEXT("MilesWorld/Model");
        Port=FMath::RandRange(18060,28990);
        Token=FGuid::NewGuid().ToString(EGuidFormats::Digits);
        FString Args=FString::Printf(TEXT("-m \"%s\" --host 127.0.0.1 --port %d --api-key %s --ctx-size 4096 --threads 4 --parallel 1 --no-webui --no-warmup --log-disable"),*(Dir/TEXT("vale.gguf")),Port,*Token);
        Brain=FPlatformProcess::CreateProc(*(Dir/TEXT("runtime/llama-server.exe")),*Args,false,true,true,nullptr,0,*Dir,nullptr);
        if(!Brain.IsValid()){SaveIssue=TEXT("Local storyteller unavailable");}
    }
    SaveIssue.Empty();
    Accord(Neighbor/2,InputLine);

    Question=InputLine;InputLine.Empty();Answer.Empty();Waiting=true;Retries=0;RequestId++;
    StoryDeadline=FPlatformTime::Seconds()+180;RetryIn=.1f;
#endif
}

void AValePawn::Reply()
{
    RetryIn=0;
    auto Req=FHttpModule::Get().CreateRequest();
    Req->SetURL(FString::Printf(TEXT("http://127.0.0.1:%d/v1/chat/completions"),Port));
    Req->SetVerb(TEXT("POST"));
    Req->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Token);
    Req->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
    Req->SetTimeout(90);
    TArray<TSharedPtr<FJsonValue>> Messages;
    auto Add=[&](FString Sender,FString Content){
        auto Obj=MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("role"),Sender);Obj->SetStringField(TEXT("content"),Content);
        Messages.Add(MakeShared<FJsonValueObject>(Obj));
    };
    int Town=Neighbor/2;

    FString Brief=FString::Printf(TEXT("You are %s, a friendly %s of %s in Miles' World, a fantasy block game for children. Your neighbor is %s. Your trade is %s. You have %d homes. It is %s. Answer in simple English in character in 1 or 2 short sentences under 30 words. Only discuss this imaginary world, building, animals and adventures. Redirect other topics to your village. Never ask for personal details or give real world advice. No markup or actions. You cannot change the game."),Citizen(Neighbor),Career(Neighbor),TownName(Town),Present(Neighbor^1)?Citizen(Neighbor^1):TEXT("no longer here"),Offer(Town),Data->Stages[Town],Night()?TEXT("night"):TEXT("day"));
    const TCHAR* VoiceNotes[]={
        TEXT("You judge metal by its ringing sound. Flint once bent your tongs. You are curious and direct."),
        TEXT("You joke about your crooked tongs. You admire Ash but compete over the neatest blade."),
        TEXT("You know every shoal and lost a net to a crafty crab. Pearl pilots the ferry."),
        TEXT("You are a practical ferry pilot. Reef ties excellent knots. You watch the tide."),
        TEXT("You are a patient mason. You miss your old shovel. Grove borrows it to plant oaks."),
        TEXT("You collect tiny acorns. Fern lent you a shovel. Your newest oak just took root."),
        TEXT("You scout with kites. Gale saved your favorite kite from a gust."),
        TEXT("You mind the windmill. You think an owl stole your hat. Zephyr flies kites.")};
    Brief+=FString::Printf(TEXT(" Your regular task is %s. Your partner is a %s. You work together using %s to restock your village shop."),Duty(Neighbor),Present(Neighbor^1)?Career(Neighbor^1):TEXT("vacant position"),Harvest(Town));
    Brief+=FString::Printf(TEXT(" %s The time is %02d:%02d. There are %d trades in stock, and this visitor has completed %d trades here. Game facts: use K for villages, I to furnish homes, G to change mode, X to sleep at a bed after 19:00 if enemies are clear. Only mention relevant facts. Use earlier turns to resolve pronouns and follow-ups. Answer the actual question before adding color. Speak directly, no repeated greetings, lists, or stage directions. Ask a short question occasionally. Do not pretend a transaction happened."),VoiceNotes[Neighbor],int(Data->Hour),int(Data->Hour*60)%60,Data->Supplies[Town],Data->Favor[Town]);
    Brief+=FString::Printf(TEXT(" The visitor is in %s mode. Their current companion is %s. Z catches wildlife, O opens training, Y summons and L uses a move. A Lagoon spring flows seven blocks across a flat floor. Remember facts told to you about pets. If you do not know something, say so."),Survival?TEXT("Survive"):TEXT("Explore"),Partner<0?TEXT("not summoned"):Family(Partner/500));
    if(Data->Treaties&(1<<Town))Brief+=TEXT(" Your council has accepted peace. You will not attack other settlements. Thank the visitor if relevant.");
    else if(Data->Season>=480)Brief+=TEXT(" There is a dispute over river rights between the four villages. You worry about fighting. Invite the player to ask your council to make peace if relevant.");
    const TCHAR* Landmarks[]={TEXT("a brick furnace hall with copper, a hearth and an anvil"),TEXT("a covered pier market with boat-shaped eaves and tide pools"),TEXT("a stone lodge with a rooftop tree, planted terraces and bookshelves"),TEXT("an arched marble observatory with a spire and a golden sky dial")};
    Brief+=FString::Printf(TEXT(" Your village design features %s. Construction may still be in progress."),Landmarks[Town]);
    Add(TEXT("system"),Brief);
    const auto& History=Conversations[Neighbor];
    for(int I=0;I<History.Num();I++)Add(I%2?TEXT("assistant"):TEXT("user"),History[I]);
    Add(TEXT("user"),Question);
    auto Json=MakeShared<FJsonObject>();
    Json->SetArrayField(TEXT("messages"),Messages);Json->SetNumberField(TEXT("max_tokens"),70);Json->SetNumberField(TEXT("temperature"),.45);
    FString Body;
    FJsonSerializer::Serialize(Json,TJsonWriterFactory<>::Create(&Body));
    Req->SetContentAsString(Body);
    Req->OnProcessRequestComplete().BindWeakLambda(this,[this,Serial=RequestId](FHttpRequestPtr,FHttpResponsePtr Resp,bool Ok){
        if(RequestId!=Serial || Menu!=7)return;
        if((!Ok || !Resp || Resp->GetResponseCode()==503) && ++Retries<90 && FPlatformTime::Seconds()<StoryDeadline && Brain.IsValid() && FPlatformProcess::IsProcRunning(Brain)){
            RetryIn=1.f;return;
        }
        Waiting=false;
        TSharedPtr<FJsonObject> Result;
        const TArray<TSharedPtr<FJsonValue>>* Choices=nullptr;
        if(Ok && Resp && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()),Result) && Result &&
           Result->TryGetArrayField(TEXT("choices"),Choices) && Choices->Num()){
            auto Item=(*Choices)[0]->AsObject();
            const TSharedPtr<FJsonObject>* Msg=nullptr;
            if(Item && Item->TryGetObjectField(TEXT("message"),Msg) && (*Msg)->TryGetStringField(TEXT("content"),Answer)){
                Answer=Answer.TrimStartAndEnd().Replace(TEXT("\n"),TEXT(" ")).Left(238);
                if(!Answer.IsEmpty()){
                    VillagerAudio::Say(this);
                    auto& Turns=Conversations[Neighbor];
                    Turns.Add(Question);Turns.Add(Answer);
                    if(Turns.Num()>10)Turns.RemoveAt(0,2);
                }
                if(Test)UE_LOG(LogTemp,Display,TEXT("LIFE response length %d"),Answer.Len());
            }
        }
        if(Answer.IsEmpty())SaveIssue=TEXT("Storyteller unavailable. Try again.");
    });
    if(!Req->ProcessRequest()){Waiting=false;SaveIssue=TEXT("Could not connect locally");}
}

void AValePawn::Journal(APlayerController* PC)
{
    auto Press=[this,PC](FKey Key){return PadPress.Contains(Key) || PC->WasInputKeyJustPressed(Key);};
    int W,H;PC->GetViewportSize(W,H);
    Vale::Layout L(W,H);float X=0,Y=0;
    bool Click=Pointer(PC,X,Y) && Press(EKeys::LeftMouseButton);
    X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S;
    if(Menu==7){
        if(Click && FMath::Abs(X)<340 && Y>358 && Y<409){Trade(Neighbor/2);return;}
        if(Waiting)return;
        if(Data->Season>=480 && !(Data->Treaties&(1<<(Neighbor/2))) && (Press(EKeys::F2) || Press(EKeys::Gamepad_FaceButton_Top) || (Click && FMath::Abs(X)<340 && Y>=209 && Y<250))){
            if(!Visiting && Accord(Neighbor/2,TEXT("make peace"))){
                Question=TEXT("Can we make peace?");Answer=SaveIssue;SaveIssue.Empty();InputLine.Empty();
            }
            return;
        }
        if(Press(EKeys::Enter) || (Click && X>225 && X<340 && Y>270 && Y<326)){Ask();return;}
        if(Press(EKeys::BackSpace) && InputLine.Len())InputLine.LeftChopInline(1);
        bool Shift=PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);
        for(TCHAR Ch='A';Ch<='Z';Ch++)if(Press(FKey(FName(*FString::Chr(Ch)))))InputLine.AppendChar(Shift?Ch:FChar::ToLower(Ch));
        const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        for(int I=0;I<10;I++)if(Press(Digits[I]))InputLine.AppendChar(Shift && I==1?'!':'0'+I);
        if(Press(EKeys::SpaceBar))InputLine+=TEXT(" ");
        if(Press(EKeys::Slash))InputLine+=TEXT("?");
        if(Press(EKeys::Period))InputLine+=TEXT(".");
        if(Press(EKeys::Comma))InputLine+=TEXT(",");
        if(Press(EKeys::Semicolon))InputLine+=Shift?TEXT(":"):TEXT(";");
        if(Press(EKeys::Apostrophe))InputLine+=TEXT("'");
        InputLine.LeftInline(90);
        return;
    }
    if(Click && (Menu==10 || Menu==6) && X>=340 && X<490 && Y>=0 && Y<54){Open(0);return;}
    if(Menu==10){
        const FKey Parts[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero};
        int Over=-1;
        for(int I=0;I<10;I++){
            float A=-465+(I%5)*188,B=60+(I/5)*127;
            if(X>=A && X<A+179 && Y>=B && Y<B+118)Over=I;
            if(Press(Parts[I])){Equipped=false;Select(Vale::Device(I));Open(0);return;}
        }
        if(Over>=0 && Over!=Hover)Choice=Over;
        Hover=Over;
        Choice=(Choice+10+Press(EKeys::Right)-Press(EKeys::Left)+5*(Press(EKeys::Down)-Press(EKeys::Up)))%10;
        if(Click && Over>=0)Choice=Over;
        if(Press(EKeys::Enter)||(Click && X>=210 && X<465 && Y>=424 && Y<476)){
            Equipped=false;Select(Vale::Device(Choice));Open(0);return;
        }
        if(Press(EKeys::F6))Open(0);
        return;
    }
    if(Menu==8 && Click && FMath::Abs(X)<340 && Y>=429 && Y<469){Open(10);return;}
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    Hover=-1;
    for(int I=0;I<(Menu==6?Data->Towns.Num():5);I++){
        if(FMath::Abs(X)<(Menu==6?512:340) && Y>=77+I*70 && Y<141+I*70)Hover=I;
        if(Menu==6 && !Visiting && SiegeId<0 && Data->Towns.Num()==4 &&
            ((Click && Hover==I && X>=254 && X<405 && Y>=77+I*70 && Y<141+I*70)
             || (Press(Keys[I]) && (PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift))))){
            TrackScout(I);return;
        }
        if(Press(Keys[I]) || (Click && Hover==I)){
            if(Menu==6)VisitTown(I);
            else {Equipped=false;Select(Vale::Bed+I);Open(0);}
            return;
        }
    }
}


void AValePawn::VoiceStop()
{
    if(IsValid(Speech))Speech->Stop();
    if(VoiceProcess.IsValid()){
        if(FPlatformProcess::IsProcRunning(VoiceProcess))FPlatformProcess::TerminateProc(VoiceProcess,true);
        FPlatformProcess::CloseProc(VoiceProcess);
        VoiceProcess.Reset();
    }
    if(VoiceRead)FPlatformProcess::ClosePipe(VoiceRead,nullptr);
    VoiceRead=nullptr;VoicePort=0;VoicePending=-1;VoiceKey.Empty();VoiceHandshake.Empty();
    VoiceStatus=TEXT("Off");
}

void AValePawn::VoiceToggle()
{
    LiveVoices=!LiveVoices;
    if(LiveVoices)VoiceStart();else VoiceStop();
    if(!Test){
        GConfig->SetBool(TEXT("MilesWorld"),TEXT("LiveVoices"),LiveVoices,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
}

void AValePawn::VoiceStart()
{
    FString VoiceDir=FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"))/TEXT("MilesWorld/VoxCPM2");
    FString Python=VoiceDir/TEXT("venv/Scripts/python.exe");
    FString Script=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Tools/VillagerVoice/launch.py"));
    LiveVoices=false;
    VoiceStatus=TEXT("Setup needed");
    if(!FPaths::FileExists(Python)||!FPaths::FileExists(Script)||!FPaths::FileExists(VoiceDir/TEXT("model/model.safetensors")))return;
    void* Write=nullptr;
    VoiceStatus=TEXT("Unavailable");
    if(!FPlatformProcess::CreatePipe(VoiceRead,Write))return;
    FString Args=FString::Printf(TEXT("-u \"%s\" --parent %u%s"),*Script,FPlatformProcess::GetCurrentProcessId(),Test?TEXT(" --test"):TEXT(""));
    VoiceProcess=FPlatformProcess::CreateProc(*Python,*Args,false,true,true,nullptr,0,nullptr,Write);
    FPlatformProcess::ClosePipe(nullptr,Write);
    if(!VoiceProcess.IsValid()){VoiceStop();VoiceStatus=TEXT("Unavailable");return;}
    VoiceDeadline=FPlatformTime::Seconds()+120;
    LiveVoices=true;VoiceStatus=TEXT("Loading...");
}

void AValePawn::VoiceTick()
{
    double Now=FPlatformTime::Seconds();
    if(Now<VoiceCheck)return;
    VoiceCheck=Now+.25;
    if(!FPlatformProcess::IsProcRunning(VoiceProcess) || (!VoicePort && Now>VoiceDeadline)){
        int Code=0;
        FPlatformProcess::GetProcReturnCode(VoiceProcess,&Code);
        VoiceToggle();
        VoiceStatus=Code==12?TEXT("Low VRAM"):TEXT("Unavailable");
        UE_LOG(LogTemp,Warning,TEXT("VOX disabled code=%d"),Code);
        return;
    }
    if(VoicePort)return;
    VoiceHandshake+=FPlatformProcess::ReadPipe(VoiceRead);
    FString Number,Key;
    if(!VoiceHandshake.Contains(TEXT("\n")) || !VoiceHandshake.Split(TEXT(" "),&Number,&Key))return;
    Key.TrimStartAndEndInline();
    int Value=FCString::Atoi(*Number);
    if(Value<1024 || Value>65535 || Key.Len()!=64)return;
    VoicePort=Value;VoiceKey=Key;VoiceHandshake.Empty();VoiceStatus=TEXT("On");
    UE_LOG(LogTemp,Display,TEXT("VOX ready"));
    if(Menu==7 && VoicePending==RequestId)VillagerAudio::Say(this);
    VoicePending=-1;
}
