#include "Vale.h"
#include "WorldRecord.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"

FString AValePawn::SaveKey(int Id)
{
    if(Id<0)return FString::Printf(TEXT("ValeCopy_%d"),-Id);
    return Id?FString::Printf(TEXT("ValeSeed_%d"),Id):FString(TEXT("MilesWorld_02"));
}

FString AValePawn::WorldLabel(int Seed,const FString& Title)
{
    if(!Title.IsEmpty())return Title.Left(22);
    return Seed?FString::Printf(TEXT("Wildlands %d"),Seed):FString(TEXT("Lantern Lake"));
}

void AValePawn::CaptureView(int32 W,int32 H,const TArray<FColor>& Pixels)
{
    UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
    TakingPhoto=false;
    if(!Data || W<=0 || H<=0 || Pixels.Num()!=W*H)return;
    TArray<FColor> Small;
    FImageUtils::ImageResize(W,H,Pixels,320,180,Small,false);
    FImageUtils::ThumbnailCompressImageArray(320,180,Small,Data->Postcard);
    Dirty=true;
    if(Menu==3 && LibraryAction==0)ReadLibrary();
}

void AValePawn::StartFresh()
{
    int Seed;
    do Seed=FMath::RandRange(1,99999999);while(Seed==WorldSeed || UGameplayStatics::DoesSaveGameExist(SaveKey(Seed),0));
    LoadWorld(Seed);
}

void AValePawn::ReadLibrary()
{
    Library.Reset();Worlds.Reset();Photos.Reset();
    TArray<int> IDs={SaveId};
    const FString Root=FPaths::ProjectSavedDir()/TEXT("SaveGames");
    if(!Test){
        if(UGameplayStatics::DoesSaveGameExist(SaveKey(0),0))IDs.AddUnique(0);
        for(bool Copy:{false,true}){
            TArray<FString> Names;
            IFileManager::Get().FindFiles(Names,*(Root/(Copy?TEXT("ValeCopy_*.sav"):TEXT("ValeSeed_*.sav"))),true,false);
            for(auto& Filename:Names){
                int Number=FCString::Atoi(*Filename.Mid(9));
                int Id=Copy?-Number:Number;
                if(Number>0 && Number<=99999999 && Filename==SaveKey(Id)+TEXT(".sav"))IDs.AddUnique(Id);
            }
        }
    }
    TMap<int,FDateTime> Dates;
    for(int Id:IDs)Dates.Add(Id,IFileManager::Get().GetTimeStamp(*(Root/(SaveKey(Id)+TEXT(".sav")))));
    IDs.Sort([&](int A,int B){return A!=B && (A==SaveId || (B!=SaveId && Dates[A]>Dates[B]));});
    for(int Id:IDs){
        if(Id>=0)Worlds.AddUnique(Id);
        auto* Record=Id==SaveId?Data.Get():Vale::ReadWorld(SaveKey(Id));
        if(!Record)continue;
        int Seed=Id<0?Record->OriginalSeed:Id;
        Library.Add(FEntry{Id,Seed,WorldLabel(Seed,Record->WorldTitle),Id==SaveId?FString(TEXT("Current")):Dates[Id].ToString(TEXT("%Y-%m-%d")),Id==SaveId?Survival:Record->SurviveMode,Record->Relics});
        Photos.Add(Record->Postcard.Num()?FImageUtils::ImportBufferAsTexture2D(Record->Postcard):nullptr);
    }
    Worlds.Sort();Choice=FMath::Clamp(Choice,0,Library.Num()-1);
}

void AValePawn::BrowseWorlds(APlayerController* PC)
{
    auto Press=[&](FKey Key){return PadPress.Contains(Key)||PC->WasInputKeyJustPressed(Key);};
    int W,H;PC->GetViewportSize(W,H);Vale::Layout L(W,H);
    float X=0,Y=0;bool Click=Pointer(PC,X,Y)&&Press(EKeys::LeftMouseButton);
    X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S;
    auto Hit=[&](int A,int B,int Width,int Tall){return Click && X>=A && Y>=B && X<A+Width && Y<B+Tall;};
    bool Back=Press(EKeys::Escape)||Hit(293,0,120,55);
    if(Back || (!LibraryAction && Press(EKeys::N))){
        if(LibraryAction){LibraryAction=0;SaveIssue.Empty();return;}
        Open(FromTitle?11:5);return;
    }
    if(!Library.IsValidIndex(Choice))return;
    if(LibraryAction){
        if(LibraryAction==1){
            bool Shift=PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);
            for(TCHAR Ch='A';Ch<='Z';Ch++)if(Press(FKey(FName(*FString::Chr(Ch)))))EditName.AppendChar(Shift?Ch:FChar::ToLower(Ch));
            if(Press(EKeys::SpaceBar))EditName+=TEXT(" ");
            if(Press(EKeys::BackSpace)&&EditName.Len())EditName.LeftChopInline(1);
            EditName.LeftInline(22);
        }
        if(!Press(EKeys::Enter)&&!Hit(-165,300,330,54))return;
        int Id=Library[Choice].Id;
        if(Test)return;
        auto* Record=Id==SaveId?Data.Get():Vale::ReadWorld(SaveKey(Id));
        if(!Record){SaveIssue=TEXT("Cannot open this save");return;}
        bool Ok=false;
        if(LibraryAction==1){
            auto Old=Record->WorldTitle;
            Record->WorldTitle=EditName.TrimStartAndEnd();
            if(Id==SaveId){Save();Ok=!Dirty;}
            else Ok=UGameplayStatics::SaveGameToSlot(Record,SaveKey(Id),0);
            if(!Ok)Record->WorldTitle=Old;
        }else if(Id!=SaveId){
            // Move to a unique recovery file. No permanent delete.
            FString Root=FPaths::ProjectSavedDir()/TEXT("SaveGames");
            FString SourceFile=Root/(SaveKey(Id)+TEXT(".sav"));
            FString ArchivePath=Root/(TEXT("Archived_")+FGuid::NewGuid().ToString()+TEXT("_")+SaveKey(Id)+TEXT(".sav"));
            Ok=IFileManager::Get().Move(*ArchivePath,*SourceFile,false);
        }
        if(!Ok){SaveIssue=TEXT("Could not update this world");return;}
        LibraryAction=0;ReadLibrary();return;
    }
    int First=Choice/3*3;
    int Step=Press(EKeys::Down)+Press(EKeys::Right)+Press(EKeys::MouseScrollDown)-Press(EKeys::Up)-Press(EKeys::Left)-Press(EKeys::MouseScrollUp);
    if(Hit(300,47,48,32))Step=-1;
    if(Hit(355,47,48,32))Step=1;
    Choice=(Choice+Library.Num()+Step)%Library.Num();
    for(int J=0;J<3;J++)if(Hit(-400,84+J*96,800,90)&&Library.IsValidIndex(First+J))Choice=First+J;
    auto Row=Library[Choice];
    if(Press(EKeys::Insert)||Hit(-400,382,145,42)){NewSeedPage=true;SeedEntry.Empty();SaveIssue.Empty();return;}
    if(Press(EKeys::R)||Hit(-249,382,117,42)){LibraryAction=1;EditName=Row.Title;SaveIssue.Empty();return;}
    if(Press(EKeys::Delete)||Hit(8,382,116,42)){
        if(Row.Id==SaveId){SaveIssue=TEXT("Visit another world before archiving this one");return;}
        LibraryAction=2;SaveIssue.Empty();return;
    }
    if(Press(EKeys::D)||Hit(-126,382,128,42)){
        if(Test)return;
        auto* Record=Row.Id==SaveId?Data.Get():Vale::ReadWorld(SaveKey(Row.Id));
        if(!Record){SaveIssue=TEXT("Cannot read world");return;}
        int Id;
        do Id=-FMath::RandRange(1,99999999);while(UGameplayStatics::DoesSaveGameExist(SaveKey(Id),0));
        auto* Copy=DuplicateObject<UValeSave>(Record,this);
        Copy->OriginalSeed=Row.Seed;Copy->WorldTitle=Row.Title.Left(17)+TEXT(" copy");
        if(Row.Id==SaveId)Copy->SurviveMode=Survival;
        if(!UGameplayStatics::SaveGameToSlot(Copy,SaveKey(Id),0)){SaveIssue=TEXT("Could not save copy");return;}
        ReadLibrary();Choice=Library.IndexOfByPredicate([&](const FEntry& Item){return Item.Id==Id;});
        if(Choice<0)Choice=0;
        SaveIssue=TEXT("Independent copy saved");return;
    }
    if(Press(EKeys::Enter)||Hit(136,382,264,42)){
        if(Row.Id==SaveId)Open(0);
        else LoadWorld(Row.Id);
    }
}
