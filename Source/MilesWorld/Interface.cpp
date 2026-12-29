#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Misc/ScopeExit.h"
#include "Talents.h"
#include "CompanionLayout.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "Engine/Font.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"

// Horizontal UV spans of the original wooden title, in 1672 x 941 cover coordinates.
// Computed once, so the same art works in both the editor and cooked builds.
static const TArray<FIntVector>& LogoSpans()
{
    static const TArray<FIntVector> Strips=[](){
        const TArray<TArray<FIntPoint>> Edges={
    {{214,186},{214,176},{218,171},{214,168},{215,161},{225,151},{218,150},{218,143},{233,132},{235,126},{245,120},{256,123},{266,119},{271,122},{298,122},{313,140},{321,158},{344,121},{395,121},{406,131},{411,121},{457,121},{466,130},{472,122},{516,122},{534,158},{531,196},{540,194},{543,202},{558,198},{558,140},{564,122},{660,122},{671,141},{694,122},{733,122},{728,115},{734,111},{730,102},{738,92},{745,92},{755,107},{762,99},{775,100},{777,112},{784,105},{819,105},{826,115},{825,159},{803,198},{780,198},{777,187},{772,196},{785,211},{781,257},{777,281},{750,310},{694,310},{674,295},{669,310},{570,310},{565,298},{559,310},{470,310},{465,302},{460,310},{410,311},{405,303},{399,311},{347,311},{333,286},{309,287},{304,282},{300,311},{241,311},{216,280},{228,201},{219,197}},
    {{835,163},{844,124},{895,123},{903,136},{912,177},{926,123},{956,123},{971,159},{982,123},{1007,123},{999,116},{1000,106},{1012,104},{1029,112},{1036,104},{1045,104},{1048,111},{1056,103},{1065,104},{1064,116},{1073,122},{1121,123},{1146,145},{1157,123},{1236,123},{1260,141},{1271,122},{1320,122},{1330,136},{1334,202},{1345,196},{1353,183},{1350,156},{1371,122},{1454,123},{1496,159},{1502,254},{1473,289},{1446,309},{1364,310},{1360,305},{1355,310},{1263,310},{1258,306},{1254,310},{1214,310},{1203,293},{1195,310},{1146,310},{1141,294},{1119,310},{1051,310},{1019,281},{1016,270},{1001,310},{946,310},{934,283},{925,309},{874,309}}
        };
        TArray<FIntVector> Result;
        for(const auto& Poly:Edges)for(int Y=91;Y<312;Y++){
            TArray<int,TInlineAllocator<24>> Cuts;
            for(int J=0;J<Poly.Num();J++){
                auto A=Poly[J],B=Poly[(J+1)%Poly.Num()];
                if((A.Y>Y)==(B.Y>Y))continue;
                Cuts.Add(A.X+(Y-A.Y)*(B.X-A.X)/(B.Y-A.Y));
            }
            Cuts.Sort();
            for(int J=1;J<Cuts.Num();J+=2)Result.Add({Cuts[J-1],Y,Cuts[J]-Cuts[J-1]});
        }
        return Result;
    }();
    return Strips;
}

Vale::Layout::Layout(float Width,float ScreenH)
{
    W=Width;H=ScreenH;S=FMath::Min(W/1280,H/720);CX=W/2;
    Unit=64*S;Top=H/2-240*S;Bar=H-90*S;
}
int Vale::Layout::Hit(float X,float Y,bool Studio) const
{
    float A=(X-CX)/S,B=(Y-Top)/S;
    if(Studio)
    {
        if(A<64 || A>502)return -1;
        if(B>=382 && B<434)return 70;
        if(B>=445 && B<493)return 99;
        if(B>=136 && B<366 && (A<310 || A>452))
            return 50+int((B-136)/46)*2+(A>452);
    }
    else
    {
        if(A>=265 && A<317 && B>=6 && B<62)return 99;
        if(A>=-288 && A<288)
        {
            int Column=int((A+288)/64);
            if(B>=92 && B<284)return 1+Column+9*int((B-92)/64);
            if(B>=289 && B<338 && A< -98)return Practice;
            if(B>=356 && B<420)return 40+Column;
        }
    }
    return -1;
}

namespace LanternTypography
{
    enum Weight { Regular, Semi, Bold, Black };
    const FName Faces[]={TEXT("Regular"),TEXT("Semibold"),TEXT("Bold"),TEXT("Black")};
}

// Read the same installed typefaces as Design/Lantern.html. No system fonts are redistributed.
void AValeHUD::InitLanternFont()
{
    LanternFont=NewObject<UFont>(this);
    LanternFont->FontCacheType=EFontCacheType::Runtime;
    auto& Family=LanternFont->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    const FString Folder=FPlatformMisc::GetEnvironmentVariable(TEXT("WINDIR"))/TEXT("Fonts");
    const TCHAR* Names[]={TEXT("segoeui.ttf"),TEXT("seguisb.ttf"),TEXT("segoeuib.ttf"),TEXT("seguibl.ttf")};
    for(int I=0;I<4;I++){
        FString File=Folder/Names[I];
        if(!FPaths::FileExists(File))File=FPaths::EngineContentDir()/TEXT("Slate/Fonts")/(I<2?TEXT("Roboto-Regular.ttf"):TEXT("Roboto-Bold.ttf"));
        Family.Emplace(LanternTypography::Faces[I],File,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    }
}

void AValeHUD::DrawHUD()
{
    using namespace Vale;
    Super::DrawHUD();
    auto* P=Cast<AValePawn>(GetOwningPawn());
    if(!P||!P->Data||!Canvas||P->TakingPhoto)return;
    static int Frames=0;
    if(++Frames==4){
        int Launch=0;
        if(FParse::Value(FCommandLine::Get(),TEXT("ValeLaunch="),Launch) && Launch>0)
            FFileHelper::SaveStringToFile(TEXT("Ready"),*(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Ready%d.flag"),Launch)));
        UE_LOG(LogTemp,Display,TEXT("Miles' World ready %dx%d"),Canvas->SizeX,Canvas->SizeY);
    }
    auto& D=*P->Data;
    Layout L(Canvas->SizeX,Canvas->SizeY);
    float S=L.S,C=L.CX,M=L.H/2;
    FLinearColor Ink(.009f,.019f,.034f,.94f),TileBg(.037f,.066f,.085f,.98f),MintColor(.29f,1.f,.75f),Paper(.94f,.98f,1),Dim(.51f,.67f,.74f),Amber(1,.71f,.18f);
    if(P->Monitor && !P->Menu){PatrolMap(P);return;}
    Ink=FLinearColor(.005f,.023f,.019f,.97f);
    TileBg=FLinearColor(.016f,.061f,.048f,.98f);
    Paper=FLinearColor::FromSRGBColor(FColor(255,241,206));
    Amber=FLinearColor(1,.61f,.14f);
    const FLinearColor Butter(1,.76f,.32f);
    Dim=FLinearColor(.59f,.74f,.63f);
    MintColor=FLinearColor(.35f,.86f,.61f);
    if(P->Menu && P->Menu!=2)DrawRect(FLinearColor(.002f,.012f,.009f,P->Menu==11 || P->Menu==5?.67f:.72f),0,0,L.W,L.H);
    auto Rect=[&](float X,float Y,float W,float H,FLinearColor Col){DrawRect(Col,C+X*S,L.Top+Y*S,W*S,H*S);};
    auto Chip=[&](float X,float Y,float W,float H,FLinearColor Col){
        bool Warm=Col==Amber || Col==Butter;
        if(Warm)Rect(X+5,Y+5,W-10,H,FLinearColor(.002f,.01f,.008f,.66f));
        Rect(X+5,Y,W-10,5,Warm?FLinearColor(1,.91f,.54f):Col);Rect(X,Y+5,W,H-10,Col);
        Rect(X+5,Y+H-5,W-10,5,Warm?FLinearColor(.67f,.25f,.035f):FLinearColor(Col.R*.53f,Col.G*.48f,Col.B*.39f,Col.A));
    };
    auto Frame=[&](float X,float Y,float W,float H){
        Chip(X-10,Y-10,W+20,H+20,Ink);
        Rect(X-5,Y-10,W+10,3,FLinearColor(.08f,.18f,.11f));
    };
    using namespace LanternTypography;
    if(!LanternFont)InitLanternFont();
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    // CSS pixels in the 1440 x 810 study, scaled once and converted to Slate points.
    const float Px=S*1280.f/1440.f;
    auto Type=[&](const FString& Str,float X,float Y,float CssSize,Weight Face,FLinearColor Color,bool Center=false,float Tracking=0.f,bool MeasureOnly=false){
        if(Str.IsEmpty())return 0.f;
        FSlateFontInfo Info(LanternFont.Get(),CssSize*Px*.75f,Faces[Face]);
        auto Bounds=Measure->Measure(Str,Info);
        float Width=Bounds.X+(Str.Len()-1)*Tracking*Px;
        if(!MeasureOnly){
            FVector2D Pos(FMath::RoundToFloat(C+X*S-(Center?Width*.5f:0)),FMath::RoundToFloat(L.Top+Y*S-Bounds.Y*.5f));
            FCanvasTextItem Run(Pos,FText::FromString(Str),Info,Color);
            Run.HorizSpacingAdjust=Tracking*Px;
            Canvas->DrawItem(Run);
        }
        return Width/S;
    };
    auto Label=[&](const FString& Str,float X,float Y,float Scale,FLinearColor Col,bool Center=false){
        if(Scale>=1.5f)Type(Str,X,Y,Scale*23,Black,Col,Center,-1.3f);
        else Type(Str,X,Y,Scale*18,Scale>=1.03f?Bold:Regular,Col,Center);
    };
    if(P->SeedTime>=0){
        float Fade=FMath::SmoothStep(0.f,.45f,P->SeedTime)*(1-FMath::SmoothStep(4.1f,5.f,P->SeedTime));
        if(Fade>0){
            Chip(-129,422,258,45,FLinearColor(.005f,.023f,.019f,.9f*Fade));
            Type(FString::Printf(TEXT("SEED    %08d"),P->WorldSeed),0,443,19,Black,FLinearColor(1,.78f,.33f,Fade),true,1.6f);
            Type(TEXT("Space  /  A    Skip"),C/S-103,(L.H-L.Top)/S-35,17,Semi,FLinearColor(1,.95f,.8f,Fade),true);
        }
        return;
    }
    ON_SCOPE_EXIT{
        if(!P->PadActive || !P->Menu || P->Menu==11 || P->Menu==5 || P->Menu==3 || P->Menu==9 || P->Menu==10 || P->Menu==16)return;
        if(P->PadFocus){
            float PX=L.CX+P->PadPoint.X*S,PY=L.Top+P->PadPoint.Y*S;
            DrawRect(Ink,PX-10*S,PY-10*S,20*S,20*S);
            DrawRect(Amber,PX-7*S,PY-7*S,14*S,14*S);
            DrawRect(Ink,PX-3*S,PY-3*S,6*S,6*S);
        }
        const TCHAR* Actions=P->Menu==1?TEXT("L / R  Slot     A  Equip     B  Back"):
            P->Menu==4?TEXT("A  Select    Y  Erase    X  Craft    B  Back"):
            P->Menu==7?TEXT("X  Ask about work    Y  Ask to help    R  Send    B  Back"):
            P->Menu==3?TEXT("L / R  Saves    X  Roll seed    A  Select    B  Back"):TEXT("A  Select    B  Back");
        DrawRect(Ink,L.CX-421*S,L.H-55*S,842*S,43*S);
        Type(P->PadFocus?TEXT("D-pad + right stick"):TEXT("D-pad or left stick"),-404,(L.H-L.Top)/S-34,18,Semi,MintColor);
        Type(Actions,-168,(L.H-L.Top)/S-34,18,Regular,Paper);
    };
    auto Keycap=[&](const FString& Key,float X,float Y,bool OnGold){
        float W=FMath::Max(27.f,Type(Key,0,0,16,Bold,Paper,false,0,true)+14);
        Chip(X-W*.5f,Y-13,W,26,OnGold?FLinearColor::FromSRGBColor(FColor(255,233,177)):FLinearColor::FromSRGBColor(FColor(49,86,74)));
        Type(Key,X,Y-1,16,Bold,OnGold?Ink:Paper,true);
    };
    auto BackHint=[&](float X,float Y){
        Keycap(P->PadActive?TEXT("B"):TEXT("Esc"),X+17,Y,false);
        Type(TEXT("Back"),X+48,Y,20,Regular,Paper);
    };
    auto Primary=[&](const FString& Action,float X,float Y){
        float W=Type(Action,0,0,21,Black,Ink,false,0,true);
        Keycap(P->PadActive?TEXT("A"):TEXT("Enter"),X-W*.5f-6,Y,true);
        Type(Action,X-W*.5f+(P->PadActive?19:31),Y-1,21,Black,Ink);
    };
    auto Icon=[&](int B,float X,float Y,float Side)
    {
        if(P->Icons.IsValidIndex(B))DrawTexture(P->Icons[B],C+X*S,L.Top+Y*S,Side*S,Side*S,0,0,1,1);
    };
    auto Slot=[&](int B,int I,float Y,bool Focus,bool Number)
    {
        float X=-288+64*I;
        if(Focus)Y-=6;
        if(Focus)Chip(X,Y,64,66,Butter);
        else {Rect(X+2,Y+2,60,60,TileBg);Rect(X+2,Y+58,60,4,Ink);}
        Icon(B,X+12,Y+12,43);
        if(Number)Type(FString::FromInt(I+1),X+6,Y+11,14,Bold,Focus?Ink:Paper);
    };
    auto Tabs=[&](float Y){
        const TCHAR* Categories[]={TEXT("Blocks"),TEXT("Machines"),TEXT("Weapons")};
        Chip(-212,Y,424,36,Ink);
        for(int I=0;I<3;I++){
            float X=-211+I*137;
            bool Active=P->Tray()==I;
            if(Active)Chip(X+6,Y,134,36,Amber);
            Label(Categories[I],X+73,Y+17,1.03f,Active?Ink:Paper,true);
        }
    };
    if(P->Menu==1 || P->Menu==10 || P->Menu==16)Tabs(-74);
    if(P->Visiting && !P->ReadyLAN){
        Chip(-300,173,600,130,Ink);
        Type(P->CampStatus,0,213,23,Bold,Paper,true);
        Type(TEXT("Esc   Return to title"),0,265,18,Semi,Amber,true);
        return;
    }
    if(P->Menu==17){
        Frame(-342,-46,684,560);
        Type(TEXT("Local network"),-302,5,38,Black,Paper);
        Type(TEXT("Alpha 1.5.1"),206,5,17,Bold,Amber);
        Type(P->CampStatus,-302,52,17,Semi,MintColor);
        auto Rows=P->CampRows();
        for(int I=0;I<Rows.Num();I++){
            float Top=82+I*48;
            bool On=I==P->Choice;
            Chip(-302,Top,604,42,On?Amber:TileBg);
            Type(Rows[I],-283,Top+20,19,Bold,On?Ink:Paper);
        }
        if(P->Hosting || P->Visiting){
            Type(TEXT("IN THIS WORLD"),-302,217,16,Black,Amber,false,1.6f);
            int PositionNo=0;
            for(int Id=0;Id<8;Id++){
                bool Self=Id==P->ScoutId;
                if(!Self && (!P->Scouts.IsValidIndex(Id) || !P->Scouts[Id] || !P->Scouts[Id]->IsVisible()))continue;
                float X=-302+308*(PositionNo%2),Y=240+PositionNo/2*48;
                Chip(X,Y,296,41,TileBg);
                Rect(X+8,Y+7,27,27,Id?MintColor:Amber);
                Type(FString::FromInt(Id+1),X+21,Y+20,17,Black,Ink,true);
                Type(Id?TEXT("Scout"):TEXT("Host"),X+48,Y+20,19,Bold,Paper);
                FString Status=Self?TEXT("You"):FString::Printf(TEXT("%d blocks away"),FMath::RoundToInt32(FVector::Dist(D.Feet,P->Scouts[Id]->GetComponentLocation()*.01)));
                Type(Status,X+128,Y+20,16,Semi,Self?MintColor:Paper);
                PositionNo++;
            }
        }else if(P->SiegeId>=0){
            Type(TEXT("One life per scout each wave"),0,259,24,Bold,Paper,true);
            Type(TEXT("Survive together to bring back fallen teammates."),0,303,18,Semi,Dim,true);
            Type(TEXT("Enemies scale up to four players."),0,337,18,Semi,Amber,true);
        }else if(Rows.Num()==2){
            Type(TEXT("Waiting for a host"),0,275,25,Bold,Paper,true);
            Type(TEXT("On the other PC, open a world and press F9."),0,314,18,Semi,Dim,true);
            Type(TEXT("Choose Open this world to LAN."),0,340,18,Semi,Dim,true);
        }
        Type(P->SiegeId>=0?TEXT("Temporary fort    /    Anyone on your LAN can join"):P->Visiting?TEXT("Your own worlds stay on this computer."):TEXT("Anyone on this LAN can join and edit a shared world."),0,473,17,Semi,Dim,true);
        return;
    }
    if(P->Menu==11 || P->Menu==5){
        bool Title=P->Menu==11,Settings=!Title && P->OptionsPage;
        if(!Settings){
            if(P->Cover){
                const float K=.49f*S;
                for(auto Row:LogoSpans())if(Row.Z>0)
                    DrawTexture(P->Cover,C+(Row.X-858)*K,L.Top-12*S+(Row.Y-92)*K,Row.Z*K,K+.18f,
                        Row.X/1672.f,Row.Y/941.f,Row.Z/1672.f,1.f/941);
            }else Label(TEXT("MILES' WORLD"),0,46,2.8f,Amber,true);
            FString State=Title?(P->FirstVisit?TEXT("WELCOME"):TEXT("LAST PLAYED")):P->Hosting?TEXT("HOSTING"):P->Visiting?TEXT("VISITING"):TEXT("PAUSED");
            FString World=P->WorldLabel(P->WorldSeed,D.WorldTitle);
            FString Mode=P->Survival?TEXT("Survive"):TEXT("Explore");
            auto Status=FLinearColor::FromSRGBColor(FColor(231,239,223));
            float Span=Type(State,0,0,17,Black,Amber,false,2,true)+Type(World,0,0,18,Semi,Status,false,0,true)
                +Type(Mode,0,0,18,Semi,Status,false,0,true)+56;
            float X=-Span*.5f;
            X+=Type(State,X,127,17,Black,Amber,false,2);
            Rect(X+12,126,4,4,Paper);X+=28;
            X+=Type(World,X,127,18,Semi,Status);
            Rect(X+12,126,4,4,Paper);
            Type(Mode,X+28,127,18,Semi,Status);
        }else Label(TEXT("Settings & more"),0,5,1.75f,Paper,true);
        const TCHAR* Start[]={P->FirstVisit?TEXT("First steps"):TEXT("Resume"),TEXT("Saved worlds"),TEXT("New world"),TEXT("Challenges"),TEXT("Local network"),TEXT("Quit game")};
        const TCHAR* Pause[]={TEXT("Resume"),P->Visiting?TEXT("Leave world"):TEXT("Saved worlds"),TEXT("Settings & more"),TEXT("Local network"),P->Visiting?TEXT("Quit game"):TEXT("Save and quit")};
        const FString VoiceLine=FString(TEXT("Live voices    /    "))+P->VoiceStatus;
        const TCHAR* Options[]={TEXT("Back"),TEXT("Main menu"),P->Visiting?TEXT("Mode set by host"):P->Survival?TEXT("Switch to Explore"):TEXT("Switch to Survive"),
            D.Muted?TEXT("Music    /    Off"):D.Classic?TEXT("Music    /    Lantern Lake"):TEXT("Music    /    Seed score"),TEXT("Customize scout"),
            P->Rich?TEXT("Graphics    /    High"):TEXT("Graphics    /    Standard"),TEXT("Companions"),TEXT("Villages & relics"),
#if !MILES_SOURCE_EDITION
            P->TVSending?TEXT("Apple TV    /    Streaming"):TEXT("Apple TV"),
#endif
            P->Visiting?TEXT("Guide   /   Host only"):D.StepsDone==63?TEXT("Replay first steps"):D.ShowSteps?TEXT("Hide first steps"):TEXT("Show first steps"),*VoiceLine};
        if(Settings && P->Choice==10 && P->SaveIssue.IsEmpty())Label(TEXT("Optional   /   Needs 6 GiB of free video memory"),0,557,.9f,Paper,true);
        const int MenuRows=Settings?P->SettingsRows:Title?UE_ARRAY_COUNT(Start):UE_ARRAY_COUNT(Pause);
        for(int I=0;I<MenuRows;I++){
            bool On=P->Choice==I;
            float Y=Settings?43+I*44:165+I*62,H=Settings?39:55;
            auto Text=On?Ink:Paper;
            Chip(-202,Y,404,H,On?Amber:!Settings && I==MenuRows-1?Ink:TileBg);
            if(On)Rect(-196,Y,392,2,Paper);
            if(!Settings){
                static const uint8 Marks[][7]={{16,24,28,30,28,24,16},{24,31,17,17,17,17,31},{0,4,4,31,4,4,0},{31,21,31,14,4,4,14},{31,21,31,17,17,31,0},{14,21,17,21,17,21,14},{0,8,31,8,2,31,2},{14,14,4,31,17,27,27}};
                static constexpr int PauseMarks[]={0,1,6,7,4};
                int IndexMark=Title?(I==4?7:I==5?4:I):PauseMarks[I];
                for(int A=0;A<7;A++)for(int B=0;B<5;B++)if(Marks[IndexMark][A]&(16>>B))Rect(-180+4*B,Y+12+A*4,4,4,Text);
            }
            Type(Settings?Options[I]:Title?Start[I]:Pause[I],Settings?-173:-139,Y+H*.48f,20,Bold,Text);
            if(On)Chip(130,Y+H*.5f-14,58,28,FLinearColor(1,.78f,.38f));
            if(On)Type(P->PadActive?TEXT("A"):!Title && !Settings && I==0?TEXT("Esc"):TEXT("Enter"),159,Y+H*.48f,16,Bold,Text,true);
        }
        if(!Title && !Settings && !P->PadActive && P->SaveIssue.IsEmpty())Label(TEXT("K   Villages & relics       O   Companions       H   Help in game"),0,557,.95f,Paper,true);
        if(Title && P->NearbyCount()){
            int Games=P->NearbyCount();
            Frame(244,165,350,34+58*Games);
            Rect(254,176,8,8,MintColor);
            Type(TEXT("PLAY TOGETHER"),274,180,16,Black,MintColor,false,1.4f);
            Type(TEXT("Local network"),529,180,16,Semi,Dim,true);
            for(int I=0;I<Games;I++){
                FString TitleText,Info;P->NearbyLabel(I,TitleText,Info);
                bool On=P->Choice==6+I;
                float Y=199+58*I;
                Chip(244,Y,350,53,On?Amber:TileBg);
                Type(TitleText,259,Y+16,19,Bold,On?Ink:Paper);
                Type(Info,259,Y+36,15,Semi,On?Ink:Dim);
                Type(On?(P->PadActive?TEXT("A  Join"):TEXT("Enter  Join")):TEXT("Join"),542,Y+25,17,Bold,On?Ink:MintColor,true);
            }
        }
        if(Title)Type(TEXT("Alpha 1.5.1"),C/S-88,564,15,Semi,Dim,true);
        if(!P->SaveIssue.IsEmpty())Label(P->SaveIssue,0,557,1.f,Amber,true);
        return;
    }
    if(P->Menu==3){
        Frame(-430,-10,860,500);
        Type(P->NewSeedPage?TEXT("New world"):TEXT("Saved worlds"),-398,25,42,Black,Paper,false,-1.3f);
        BackHint(298,25);
        if(P->NewSeedPage){
            Label(TEXT("Leave blank for a random world or enter up to eight digits."),0,96,1.02f,Dim,true);
            Chip(-185,145,370,52,TileBg);
            Label(P->SeedEntry.IsEmpty()?FString(TEXT("Random seed")):P->SeedEntry,0,170,1.22f,Paper,true);
            Chip(-185,210,370,52,TileBg);Label(P->PadActive?TEXT("X   Roll a seed"):TEXT("R   Roll a seed"),0,234,1.04f,Paper,true);
            Chip(-185,276,370,52,TileBg);Label(TEXT("Original valley"),0,300,1.04f,Paper,true);
            bool Known=!P->SeedEntry.IsEmpty() && P->Worlds.Contains(FCString::Atoi(*P->SeedEntry));
            Chip(-185,342,370,58,Amber);Label(Known?TEXT("Play existing world"):TEXT("Create world"),0,370,1.18f,Ink,true);
            Label(TEXT("Back"),0,431,1.f,Dim,true);
        }else if(P->LibraryAction && P->Library.IsValidIndex(P->Choice)){
            bool Rename=P->LibraryAction==1;
            Label(Rename?TEXT("Type a world name"):TEXT("Archive this world?"),0,122,1.42f,Paper,true);
            Chip(-295,165,590,63,TileBg);
            Label(Rename?P->EditName+TEXT("_"):P->Library[P->Choice].Title,0,196,1.24f,Paper,true);
            Label(Rename?TEXT("Letters and spaces    /    22 characters"):TEXT("The file stays in SaveGames with an Archived_ prefix."),0,257,.95f,Dim,true);
            Chip(-165,300,330,54,Amber);Label(Rename?TEXT("Save name"):TEXT("Confirm archive"),0,326,1.14f,Ink,true);
        }else{
            int First=P->Choice/3*3;
            Label(FString::Printf(TEXT("Current first     /     %d %s"),P->Library.Num(),P->Library.Num()==1?TEXT("world"):TEXT("worlds")),-398,61,.94f,Dim);
            Label(FString::Printf(TEXT("%d / %d"),First/3+1,(P->Library.Num()+2)/3),244,61,.9f,Paper);
            Label(TEXT("<"),324,61,1.1f,Amber,true);Label(TEXT(">"),378,61,1.1f,Amber,true);
            for(int I=First;I<First+3 && P->Library.IsValidIndex(I);I++){
                const auto& Row=P->Library[I];int Y=84+96*(I-First);
                bool On=P->Choice==I;auto Text=On?Ink:Paper;
                Chip(-400,Y,800,90,On?Amber:TileBg);
                if(P->Photos[I])DrawTexture(P->Photos[I],C-392*S,L.Top+(Y+7)*S,128*S,72*S,0,0,1,1);
                else Icon(Row.Hard?Ruby:Meadow,-356,Y+12,60);
                Type(Row.Title,-235,Y+27,26,Bold,Text);
                Type(FString::Printf(TEXT("%s    /    Seed %d    /    %d relics"),Row.Hard?TEXT("Survive"):TEXT("Explore"),Row.Seed,Row.Relics),-235,Y+60,18,Regular,Text);
                Type(Row.When,320,Y+42,17,Regular,Text,true);
            }
            int Starts[]={-400,-249,-126,8,136,406};
            const TCHAR* Actions[]={TEXT("New world"),TEXT("Rename"),TEXT("Duplicate"),TEXT("Archive"),TEXT("Play selected world")};
            for(int I=0;I<5;I++){
                int W=Starts[I+1]-Starts[I]-6;
                Chip(Starts[I],382,W,42,I==4?Amber:TileBg);
                if(I==4)Primary(Actions[I],Starts[I]+W*.5f,402);
                else Type(Actions[I],Starts[I]+W*.5f,402,18,Semi,Paper,true);
            }
            if(P->SaveIssue.IsEmpty())Label(P->PadActive?TEXT("D-pad   Select      A   Play      Y   Copy      R   New"):TEXT("Arrows   Select      Enter   Play      R   Rename      D   Copy      Del   Archive"),0,453,.9f,Dim,true);
        }
        Label(P->SaveIssue,0,452,.94f,Amber,true);
        return;
    }
    if(P->Menu && P->Menu<11 && P->Menu!=3 && P->Menu!=5 && P->Menu!=9 && P->Menu!=10 && P->Menu!=1)
    {
        Rect(C/S-207,16-L.Top/S,190,48,MintColor);
        Label(TEXT("Resume game   [Esc]"),C/S-112,40-L.Top/S,1.05f,Ink,true);
    }
    if(P->Menu==15){
        auto Rows=P->TVRows();
        const float RowsTop=P->TVRowTop(Rows.Num()),Y=RowsTop-129,BottomY=RowsTop+50*Rows.Num();
        Frame(-287,Y,574,BottomY-Y+43);
        const bool Moon=P->Night();
        const float Time=GetWorld()->GetRealTimeSeconds();
        FLinearColor Sky=Moon?FLinearColor(.025f,.045f,.16f):FLinearColor(.024f,.32f,.4f);
        // A miniature living landscape in the TV, with drifting clouds and signal lights.
        Chip(-265,Y+15,124,80,Dim);
        Rect(-260,Y+20,114,66,Sky);
        Rect(-210,Y+94,14,6,Dim);Rect(-226,Y+100,46,4,Dim);
        Rect(-185,Y+32,20,20,Moon?Paper:Amber);
        if(Moon){
            Rect(-185,Y+32,20,20,Sky);
            // A stepped crescent and a single evening star.
            const int StartX[]={2,1,0,0,0,1,2};
            const int EndX[]={4,3,3,3,4,7,6};
            for(int J=0;J<7;J++)Rect(-186+3*StartX[J],Y+31+3*J,3*(EndX[J]-StartX[J]),3,Paper);
            Rect(-169,Y+33,2,7,Butter);Rect(-172,Y+36,8,2,Butter);
            for(int J=0;J<6;J++)Rect(-251+J*12,Y+26+(J*13)%19,2,2,Paper);
        }else{
            for(int J=0;J<2;J++){
                Rect(-190+J*27,Y+40,3,4,Butter);
                Rect(-177,Y+26+J*28,4,3,Butter);
            }
        }
        float Cloud=-253+FMath::FloorToFloat(FMath::Fmod(Time*3,44.f));
        Rect(Cloud,Y+45,29,4,Dim);Rect(Cloud+7,Y+40,13,5,Dim);
        for(int J=0;J<19;J++){
            int H=FMath::Max(0,6-FMath::Abs(J-6))*4+9;
            Rect(-260+6*J,Y+86-H,6,H,FLinearColor(.035f,.15f,.18f));
            int Hill=5+FMath::Abs(J-8);
            Rect(-260+6*J,Y+86-Hill,6,Hill,TileBg);
        }
        for(int X:{-248,-230,-162}){
            Rect(X-2,Y+57,5,22,Ink);Rect(X-6,Y+63,13,7,Ink);Rect(X-9,Y+69,19,6,Ink);
        }
        Type(TEXT("Apple TV"),-117,Y+37,36,Black,Paper,false,-1);
        for(int J=0;J<3;J++)Rect(-115+7*J,Y+77-5*(J+1),4,5*(J+1),
            P->TVBusy && J>int(Time*3)%3?TileBg:MintColor);
        Type(P->TVEntering?TEXT("PAIRING CODE"):P->TVSending?TEXT("STREAMING"):P->TVBusy?TEXT("CONNECTING"):TEXT("LOCAL NETWORK"),-86,Y+70,14,Black,MintColor,false,1.25f);
        FString State=P->TVEntering?TEXT("Enter the four digits shown on your TV."):P->TVStatus;
        if(!P->TVBusy && !P->TVSending && !P->TVEntering && P->TVNames.Num())State=TEXT("Choose a screen for your world.");
        Type(State,-117,Y+95,FMath::Min(17.f,17.f*375/FMath::Max(1.f,Type(State,0,0,17,Regular,Dim,false,0,true))),Regular,Dim);
        for(int I=0;I<Rows.Num();I++){
            const float Row=RowsTop+50*I;
            const bool On=P->Choice==I;
            const FLinearColor TextColor=On?Ink:Paper;
            bool Pair=Rows[I].StartsWith(TEXT("Pair with  ")),Play=Rows[I].StartsWith(TEXT("Stream to  "));
            bool Digit=P->TVEntering && I<4;
            if(On || I<Rows.Num()-1)Chip(-265,Row,530,43,On?Amber:TileBg);
            if(Digit){
                Type(FString::Printf(TEXT("Digit %d"),I+1),-242,Row+21,17,Semi,TextColor);
                Type(FString::Chr(P->TVPin[I]),0,Row+21,26,Black,TextColor,true);
                Type(TEXT("<"),-40,Row+21,22,Bold,TextColor,true);Type(TEXT(">"),40,Row+21,22,Bold,TextColor,true);
                continue;
            }
            FString Title=Pair||Play?Rows[I].Mid(11):Rows[I];
            if(Pair || Play){
                Rect(-245,Row+12,24,15,TextColor);Rect(-242,Row+15,18,9,On?Amber:TileBg);
                Rect(-239,Row+29,12,2,TextColor);
                Type(Play?TEXT("PLAY"):TEXT("PAIR"),200,Row+21,15,Black,On?Ink:MintColor,true,1.f);
            }
            float RowSize=FMath::Min(20.f,20.f*336/FMath::Max(1.f,Type(Title,0,0,20,Bold,Paper,false,0,true)));
            Type(Title,Pair||Play?-206:-243,Row+21,RowSize,Bold,TextColor);
            if(On)for(int J=0;J<4;J++)Rect(234+J*3,Row+12+J*2,3,16-J*4,Ink);
        }
        Rect(-260,BottomY+4,520,1,TileBg);
        Type(P->TVEntering?TEXT("Left / right changes a digit. Up / down selects the next row."):TEXT("Use trusted Wi-Fi. The TV may be a few seconds behind."),0,BottomY+24,15,Regular,Dim,true);
        return;
    }
    if(P->Menu==16){
        Frame(-448,-12,896,512);
        Label(TEXT("Weapons & tools"),-416,23,1.74f,Paper);
        BackHint(337,23);
        const TCHAR* Hints[]={TEXT("Dig a tunnel"),TEXT("Cut a stack of logs"),TEXT("Clear a wide path"),TEXT("Fast close strikes"),TEXT("2H   /   44 damage"),TEXT("Hold, aim and release"),TEXT("Violet beam   /   38 dmg"),TEXT("2H   /   105 damage"),TEXT("Fire three arrows")};
        for(int I=0;I<GearCount;I++){
            int X=-420+282*(I%3),Y=64+111*(I/3);
            bool On=I==P->Choice,LockedItem=P->Locked(I);
            Chip(X,Y,276,105,On?Amber:TileBg);
            Icon(Count+I,X+12,Y+18,62);
            Label(FString::FromInt(I+1),X+9,Y+12,.76f,On?Ink:Dim);
            Label(GearName(I),X+86,Y+29,1.12f,On?Ink:Paper);
            Label(Hints[I],X+86,Y+54,.91f,On?Ink:Dim);
            if(LockedItem)Label(TEXT("Craft first"),X+86,Y+80,.92f,On?Ink:Amber);
            else if(!P->Survival)Label(TEXT("Unlimited"),X+86,Y+80,.87f,On?Ink:MintColor);
            else{
                int Max=P->Capacity(I);
                Rect(X+86,Y+77,161,7,Ink);
                Rect(X+86,Y+77,161*FMath::Clamp(1.f-D.Wear.FindRef(I)/float(FMath::Max(1,Max)),0.f,1.f),7,MintColor);
            }
        }
        Label(P->HeavyGrip()?TEXT("Two hands   /   Brace blocks 35%"):P->Own(Shield)?(P->PadActive?TEXT("Hold ZL to guard"):TEXT("Hold R to guard")):TEXT("Craft a shield to guard"),-417,431,.98f,Paper);
        Label(FString::Printf(TEXT("Armor   %d%%       Relics   %d"),P->Protection(),D.Relics),-417,460,.93f,Dim);
        Chip(174,417,246,53,Amber);
        Primary(P->Locked(P->Choice)?TEXT("View recipe"):TEXT("Equip"),297,443);
        return;
    }
    auto TimeLeft=[&](){
        int Total=FMath::Max(0,FMath::CeilToInt(P->RoundTime));
        return FString::Printf(TEXT("%02d:%02d"),Total/60,Total%60);
    };
    auto PhaseName=[&](){
        return P->WaveNo?FString::Printf(TEXT("Wave %d of %d"),P->WaveNo,Trials[P->SiegeId].Waves):FString(TEXT("Build your fort"));
    };
    if(P->Menu>=11){
        bool List=P->Menu==12,Title=P->Menu==11,Paused=P->Menu==14;
        float X=List?-454:119,W=List?908:370;
        if(List){
            Frame(-480,-8,960,504);
            Label(TEXT("Challenges"),X,24,1.65f,Amber);
            Label(TEXT("One life per wave    /    Stay within 32 blocks    /    F9 to host co-op"),X,57,.91f,Paper);
            Label(TEXT("BUILD TIME          WAVES"),155,27,.85f,MintColor);
        }else{
            Frame(-520,-5,610,490);Frame(102,-5,419,490);
            if(P->Cover)DrawTexture(P->Cover,C-520*S,L.Top-5*S,610*S,343*S,0,0,1,1);
            Rect(-520,338,610,4,Amber);
            Label(Title?TEXT("LAST WORLD"):Trials[P->SiegeId].Title,-490,373,1.18f,Amber);
            Label(Title?(P->WorldSeed?FString::Printf(TEXT("Wildlands    /    %08d"),P->WorldSeed):FString(TEXT("Lantern Lake"))):
                PhaseName()+TEXT("    /    ")+(Paused?TimeLeft():FString(Trials[P->SiegeId].Detail)),-490,411,1.15f,Paper);
            Label(Title?TEXT("New game rolls a fresh seed. New world lets you choose."):
                Paused?(P->Visiting?TEXT("The host controls the clock."):TEXT("F9   /   Invite players from your network.")):P->Won?TEXT("The fort held through the last wave!"):
                P->HeartHP<=0?TEXT("The Fort Heart was destroyed."):P->SiegePlayers>1?TEXT("The whole team fell defending the fort."):FVector::Dist(P->Fort,D.Feet)>32?TEXT("You left the 32-block camp boundary."):TEXT("You fell defending the fort."),-490,452,.91f,MintColor);
            Label(Title?TEXT("Welcome"):Paused?(P->Visiting?TEXT("Team menu"):TEXT("Time out")):P->Won?TEXT("Victory!"):TEXT("Fort lost"),X,40,1.65f,Amber);
        }
        const TCHAR* Start[]={TEXT("Resume last game"),TEXT("New game"),TEXT("New world   /   Choose seed"),TEXT("Challenges"),TEXT("Quit game")};
        const TCHAR* End[]={TEXT("Resume challenge"),TEXT("Local network"),TEXT("Restart challenge"),TEXT("Main menu"),TEXT("Quit game")};
        const int Tiles[]={Brick,Moss,Needles,ChargeBox,Frost,Copper,Granite,Ruby};
        for(int I=0;I<(List?9:Title?5:Paused?(P->Visiting?3:5):3);I++){
            bool Active=I==P->Choice;
            float Y=List?81+41*I:92+65*I,H=List?36:60;
            Rect(X,Y,W,H,Active?Amber:TileBg);
            Rect(X,Y,4,H,Active?Paper:MintColor);
            auto Hue=Active?Ink:Paper;
            if(List && I<8){
                auto& A=Trials[I];
                Icon(Tiles[I],X+12,Y+2,32);
                Label(A.Title,X+56,Y+18,1.f,Hue);
                Label(A.Detail,-167,Y+18,.94f,Active?Ink:Dim);
                Label(FString::Printf(TEXT("%d min"),A.Build/60),156,Y+18,.96f,Hue);
                Label(FString::Printf(TEXT("%d x %ds"),A.Waves,A.Seconds),283,Y+18,.96f,Hue);
            }else Label(List?TEXT("Back"):Title?Start[I]:!Paused && P->Visiting && I==0?
                ((P->RematchMask&(1<<P->ScoutId))?TEXT("Voted   /   Waiting for host"):TEXT("Vote for rematch")):
                End[Paused?(P->Visiting && I==2?3:I):I+2],X+22,Y+H/2,1.09f,Hue);
        }
        if(P->Menu==13){
            Label(FString::Printf(TEXT("TEAM    /    HEART    %d / 100"),P->HeartHP),X,308,1.f,Amber);
            Label(FString::Printf(TEXT("%d damage    %d kills    %d assists"),P->FortDamage,P->FortKills,P->FortAssists),X,341,.89f,Paper);
            Label(FString::Printf(TEXT("%d built    %d trap hits    %d repairs"),P->FortBuilt,P->FortTraps,P->FortRepairs),X,371,.89f,Paper);
            Label(FString::Printf(TEXT("Field aid   %d uses    %d traps reset"),P->AidUses,P->TrapsReset),X,398,.86f,MintColor);
            if(P->SiegePlayers>1)Label(FString::Printf(TEXT("Guest votes for rematch    %d / %d"),int(FMath::CountBits64(uint64(P->RematchMask&P->ActiveMask))),P->SiegePlayers-1),X,423,.86f,MintColor);
        }
        if(List)Label(TEXT("Protect the Fort Heart. Press J nearby to repair it. Enter starts the siege early."),0,470,.88f,MintColor,true);
        else Label(P->PadActive?FString(TEXT("Switch controller connected")):P->SaveIssue.IsEmpty()?FString(TEXT("Arrow keys   /   Enter to select")):P->SaveIssue,X,451,.9f,Dim);
        return;
    }
    // All trays share one baseline. Durability strips use the margin below the slots.
    const float BarTop=(L.Bar-L.Top)/S;
    const float BarBottom=BarTop+69;
    if(P->Menu==9 || (!P->Menu && P->Partner>=0))
    {
        using CompanionUI::Bounds;
        const bool Empty=D.Collection.IsEmpty(),Guide=Empty||P->GuidePage,Pad=P->PadActive;
        const auto Green=FLinearColor::FromSRGBColor(FColor(48,89,76));
        const auto Soft=FLinearColor::FromSRGBColor(FColor(24,57,49));
        auto NameOf=[&](int Key){return Key==Talents::Crown?TEXT("Starcrown Rex"):P->Family(Key/500);};
        auto Button=[&](int Action,const FString& Title,const TCHAR* Shortcut,bool Main=false,bool Enabled=true){
            auto A=Bounds(Action);
            bool Hot=Enabled && P->Hover==Action;
            bool Gold=Main && Enabled;
            Chip(A.X,A.Y,A.W,A.H,Gold?(Hot?Butter:Amber):Hot?Green:Enabled?TileBg:Soft);
            float Y=A.Y+A.H*.5f;
            if(Shortcut && Enabled)Keycap(Shortcut,A.X+26,Y,Gold);
            Type(Title,A.X+A.W*.5f+(Shortcut && Enabled?15:0),Y-1,A.H>=50?21:18,Bold,Gold?Ink:Enabled?Paper:Dim,true);
        };
        auto Portrait=[&](int Key,float X,float Y,float SizePx){
            int K=Key/500;
            auto Pixel=[&](int A,int B,int W,int H,FLinearColor Hue){
                float U=SizePx/20;
                Rect(X+A*U,Y+B*U,W*U+.15f,H*U+.15f,Hue);
            };
            if(Key<0){
                Pixel(2,2,16,16,Ink);Pixel(3,3,14,14,Green);Pixel(5,5,10,10,Ink);
                Pixel(7,7,6,6,MintColor);Pixel(8,8,3,3,Paper);
                for(int A:{1,15})for(int B:{1,15})Pixel(A,B,4,4,Amber);
                return;
            }
            constexpr uint32 Coats[]={0xf47726,0xffedd7,0xb5bccc,0xc87533,0x44bbae,0x509ee1,0x8dca49,0xe84c21,0x98512b,0xf5bd55};
            uint32 RGB=Coats[K];
            auto Coat=FLinearColor::FromSRGBColor(FColor(RGB>>16,RGB>>8,RGB));
            if(Key/10%10){
                auto HSV=Coat.LinearRGBToHSV();HSV.R=FMath::Fmod(HSV.R+36.f*(Key/10%10),360.f);
                Coat=HSV.HSVToLinearRGB();
            }
            auto Shade=FMath::Lerp(Coat,Ink,.58f);
            auto Tip=FMath::Lerp(Coat,Paper,.23f);
            const auto Blush=FLinearColor(1,.44f,.34f);
            if(K==5||K==8){Pixel(0,6,20,9,Shade);Pixel(1,5,18,8,Coat);}
            Pixel(3,7,14,10,Shade);Pixel(2,7,16,8,Coat);Pixel(4,5,12,11,Coat);
            Pixel(5,5,10,1,Tip);Pixel(4,15,12,2,Shade);
            for(int Side=0;Side<2;Side++){
                int E=Side?14:3;
                if(K==0||K==2||K==9){
                    int Top=K==2?0:2;
                    Pixel(E,Top,3,6-Top,Shade);Pixel(E,Top+1,3,6-Top,Coat);
                    if(K!=9)Pixel(E+1,Top+2,1,5-Top,Blush);
                }
                if(K==1){Pixel(E-2,4,7,5,Amber);Pixel(E,6,3,3,Shade);}
                if(K==3){Pixel(E,1,2,5,Butter);Pixel(E-1,3,5,2,Butter);Pixel(E+2,2,2,2,Butter);}
                if(K==5){Pixel(E,2,2,5,Paper);Pixel(E,6,3,1,Dim);}
                if(K==8)Pixel(E,13,2,6,Paper);
                if(K==9)Pixel(E-1,8,5,6,Paper);
                if(K==0){Pixel(E-1,12,5,3,Paper);Pixel(E,15,3,1,Paper);}
                if(K==7)Pixel(E,8,4,1,Shade);
                Pixel(E+1,9,2,3,Ink);Pixel(E+1,9,1,1,Paper);
            }
            if(K==4||K==6||K==7)for(int A:{6,9,12})Pixel(A,3,2,3,K==7?Shade:Amber);
            Pixel(6,13,8,4,K==8?Shade:K==9?Amber:Paper);
            Pixel(8,13,4,2,K==9?Blush:Ink);
            if(K==7){Pixel(5,14,10,2,Ink);for(int A:{6,10,13})Pixel(A,14,1,1,Paper);}
            if(K==8){Pixel(8,13,4,7,Coat);Pixel(9,16,3,1,Shade);}
            if(Key==Talents::Crown){Pixel(5,2,10,3,Amber);for(int A:{5,9,13})Pixel(A,0,2,3,Amber);}
        };
        if(!P->Menu){
            int Id=P->Partner;
            Talents::Profile Kit(Id,P->Rank(Id));
            const auto& Pet=P->Herd[44];
            float HP=FMath::Clamp(float(Pet.Health)/FMath::Max(1,Pet.MaxHealth()),0.f,1.f);
            float Energy=D.TeamEnergy.FindRef(Id);
            float Pulse=.5f+.5f*FMath::Sin(GetWorld()->GetRealTimeSeconds()*6);
            auto Glyph=[&](int I,float X,float Y,FLinearColor Color){
                constexpr int Icons[][7]={
                    {3,7,14,92,56,48,72},{8,8,28,119,28,8,8},
                    {28,127,99,99,54,28,8},{0,28,28,127,28,28,0},{42,127,127,62,28,8,8}};
                for(int J=0;J<7;J++)for(int K=0;K<7;K++)if(Icons[I][J]&(64>>K))Rect(X-10+K*3,Y-10+J*3,3.1f,3.1f,Color);
            };
            if(P->CommandWheel){
                DrawRect(FLinearColor(.002f,.012f,.01f,.62f),0,0,L.W,L.H);
                int Pick=P->WheelSlot;
                for(int I=0;I<5;I++){
                    auto V=Talents::Direction(I);
                    float X=V.X*253,Y=226+V.Y*185;
                    bool Hot=Pick==I;
                    float Left=I==4?0:P->Remaining(Id,I);
                    bool Locked=!P->Survival && (I<2 || I==4);
                    bool Ready=!Locked && (I==4?Energy>=100:Left<=0);
                    if(Hot || P->Recommended==I)Chip(X-111,Y-41,222,82,Hot?Butter:MintColor);
                    Chip(X-108,Y-38,216,76,Hot?Amber:Ink);
                    Glyph(I,X-83,Y,Hot?Ink:Ready?Amber:Dim);
                    Type(I==4?Talents::Ultimate(Id):Kit.Name(I),X+14,Y-12,18,Bold,Hot?Ink:Paper,true);
                    FString Status=Locked?TEXT("Survive only"):I==4 && !Ready?FString::Printf(TEXT("Bond  %d%%"),int(Energy)):
                        !Ready?FString::Printf(TEXT("%ds"),FMath::CeilToInt(Left)):I==P->Recommended?TEXT("Suggested"):TEXT("Ready");
                    Type(Status,X+14,Y+13,16,Semi,Hot?Ink:Ready?MintColor:Dim,true);
                }
                Chip(-125,151,250,142,Ink);
                Portrait(Id,-34,156,68);
                Type(NameOf(Id),0,237,22,Black,Paper,true);
                Type(Pick<0?TEXT("Center to cancel"):Pick==4?TEXT("Ultimate"):Talents::StanceName(P->Stance(Id)),0,268,17,Semi,MintColor,true);
                Rect(P->WheelVector.X*91-4,222+P->WheelVector.Y*56-4,8,8,Amber);
                Chip(-238,448,476,72,Ink);
                Type(Pick<0?TEXT("Choose a move"):Pick==4?FString(Talents::UltimateInfo(Id)):Kit.Info(Pick,P->Mastery(Id,Pick)),0,468,18,Bold,Paper,true);
                Type(Pad?TEXT("Right stick to aim    /    Release L to choose"):TEXT("Mouse to aim    /    Release L to choose"),0,497,16,Semi,MintColor,true);
                return;
            }
            constexpr float PanelHeight=150;
            float X=-C/S+28,Y=BarBottom-PanelHeight;
            Chip(X,Y,280,PanelHeight,Ink);
            bool Action=P->RecentTime>0 && P->RecentMove>=0;
            Portrait(Id,X+8,Y+7-(Action?4*Pulse:0),52);
            const FString PetName=NameOf(Id);
            const FString LevelText=FString::Printf(TEXT("Lv %d"),Kit.Level);
            float LevelX=X+266-Type(LevelText,0,0,16,Bold,MintColor,false,0,true);
            float NameSize=18;
            while(NameSize>13 && Type(PetName,0,0,NameSize,Bold,Paper,false,0,true)>LevelX-X-72)NameSize-=.5f;
            Type(PetName,X+64,Y+19,NameSize,Bold,Paper);
            Type(LevelText,LevelX,Y+19,16,Bold,MintColor);
            Rect(X+64,Y+36,202,6,Green);Rect(X+64,Y+36,202*HP,6,HP<.3f?Amber:MintColor);
            Rect(X+64,Y+46,202,4,Green);Rect(X+64,Y+46,2.02f*Energy,4,Amber);
            for(int I=0;I<4;I++){
                float A=X+12+I*55,Left=P->Remaining(Id,I);
                if(P->Recommended==I)Chip(A-2,Y+60,40,36,FMath::Lerp(Amber,Butter,Pulse));
                Chip(A,Y+62,36,32,TileBg);
                if(Left>0){
                    Rect(A,Y+92,36*(1-Left/Kit.Cool(I)),2,MintColor);
                    Type(FString::FromInt(FMath::CeilToInt(Left)),A+18,Y+77,16,Semi,Dim,true);
                }else Glyph(I,A+18,Y+78,I<2 && !P->Survival?Dim:Paper);
            }
            Glyph(4,X+249,Y+77,Energy>=100?Butter:Dim);
            const int Mode=P->Stance(Id);
            const TCHAR* ModeHints[]={TEXT("Intercept nearby threats"),TEXT("Chase distant enemies"),TEXT("Heal and protect"),TEXT("Find ore and crypts"),TEXT("Guard this spot")};
            const TCHAR* Hint=!P->Survival && Mode!=Talents::Explorer?
                (Mode==Talents::Stay?TEXT("Wait here"):TEXT("Follow peacefully")):ModeHints[Mode];
            Type(Action?(P->RecentMove==4?Talents::Ultimate(Id):Kit.Name(P->RecentMove)):Hint,X+13,Y+107,15,Semi,Action?Amber:Dim);
            Rect(X,Y+120,280,30,Soft);
            Type(Talents::StanceName(Mode),X+13,Y+135,17,Bold,MintColor);
            if(!P->Visiting){
                const TCHAR* Key=Pad?(P->Help?TEXT("RS"):TEXT("- then RS")):TEXT("T");
                Keycap(Key,X+(Pad && !P->Help?158:182),Y+135,false);
                Type(TEXT("Cycle"),X+210,Y+135,16,Bold,Paper);
            }
            Type(FString::Printf(TEXT("%d%%"),int(Energy)),X+249,Y+107,14,Bold,Amber,true);
        }else{
        // A miniature landscape behind the selected companion.
        auto Habitat=[&](int Key,float X,float Y,float W,float H){
            const auto DaySky=FLinearColor(.045f,.22f,.235f);
            Rect(X,Y,W,H,DaySky);
            Rect(X,Y+H*.38f,W,H*.62f,FLinearColor(.085f,.32f,.29f));
            Rect(X+W-44,Y+16,24,24,Butter);
            for(int I=0;I<2;I++){
                float A=X+(I?W-56:10),B=Y+(I?33:21);
                Rect(A,B,44,6,Paper);Rect(A+12,B-5,17,6,Paper);
            }
            for(int I=0;I<10;I++){
                float Tall=H*(.23f+.035f*((7*I)%5));
                Rect(X+W*I/10,Y+H-Tall,W*.1f+.2f,Tall,Green);
            }
            for(int I:{0,1,2,3}){
                float A=X+(I>1?W-15:15)+(I==1?14:I==2?-14:0);
                float B=Y+H-16-(I==1||I==2?38:59);
                Rect(A-2,B+8,4,50,Ink);
                for(int T=0;T<4;T++)Rect(A-3-T*3,B+T*8,6+T*6,10,T%2?Soft:TileBg);
            }
            Rect(X,Y+H-18,W,18,Soft);Rect(X,Y+H-21,W,5,MintColor);
            Rect(X+W*.25f,Y+H-15,W*.5f,8,Ink);
            Portrait(Key,X+W*.5f-H*.38f,Y+H*.145f,H*.76f);
        };
        Portrait(-1,-526,-87,46);
        Type(TEXT("Companions"),-468,-66,42,Black,Paper,false,-1.25f);
        Type(FString::Printf(TEXT("%d / 5,000 caught"),D.Collection.Num()),-208,-62,19,Semi,MintColor);
        if(!Empty)Button(1,Guide?TEXT("Collection"):TEXT("Guide"),Pad?TEXT("-"):TEXT("H"));
        if(P->Hover==9)Chip(414,-85,108,44,Green);
        BackHint(420,-63);
        Frame(-520,-12,352,540);Frame(-132,-12,650,540);
        auto Rows=P->BookRows();
        int Pages=FMath::Max(1,(Rows.Num()+4)/5);
        if(!Empty){
            Button(4,Pad?TEXT("ZL"):TEXT("<"),nullptr);
            Button(5,Pad?TEXT("ZR"):TEXT(">"),nullptr);
            Button(6,P->FamilyFilter<0?TEXT("All animals"):P->Family(P->FamilyFilter),nullptr);
            for(int I=0;I<5;I++){
                int N=P->BookPage*5+I;
                if(!Rows.IsValidIndex(N))break;
                int Row=Rows[N],Key=D.Collection[Row];
                auto A=Bounds(10+I);
                bool Selected=Row==D.Chosen;
                Chip(A.X,A.Y,A.W,A.H,Selected?Amber:P->Hover==10+I?Green:TileBg);
                Portrait(Key,A.X+10,A.Y+2,48);
                Type(NameOf(Key),A.X+70,A.Y+18,20,Bold,Selected?Ink:Paper);
                Type(FString::Printf(TEXT("#%03d     Lv %d"),Key%500+1,P->Rank(Key)),A.X+70,A.Y+37,16,Semi,Selected?Ink:Dim);
                if(Key==P->Partner)Type(TEXT("ACTIVE"),A.X+274,A.Y+37,14,Black,Selected?Ink:MintColor,true,1);
            }
            if(Pages>1){
                if(!Pad){Button(7,TEXT("Prev"),nullptr);Button(8,TEXT("Next"),nullptr);}
                Type(FString::Printf(TEXT("%d  /  %d"),P->BookPage+1,Pages),-344,368,19,Semi,Paper,true);
            }
            if(Pad)Type(TEXT("Up / Down"),-458,368,16,Semi,Dim,true);
            if(!Guide)Button(33,Talents::StanceName(P->Stance(D.Collection[D.Chosen])),Pad?TEXT("RS"):TEXT("T"));
        }else{
            Habitat(200,-507,2,326,215);
            Type(TEXT("Your first friend"),-344,263,29,Black,Paper,true,-.5f);
            Type(TEXT("Invite an animal closer or"),-344,308,20,Regular,Dim,true);
            Type(TEXT("catch one you can see."),-344,334,20,Regular,Dim,true);
            Type(TEXT("Cubes can be used again."),-344,396,17,Semi,MintColor,true);
        }
        Button(2,TEXT("Invite"),Pad?TEXT("Y"):TEXT("B"),Empty);
        Button(3,TEXT("Catch"),Pad?TEXT("L"):TEXT("Z"));
        if(Guide){
            Type(TEXT("How to team up"),-104,34,34,Black,Paper,false,-.8f);
            const TCHAR* Titles[]={TEXT("Aim and throw"),TEXT("Pick a favorite"),TEXT("Summon your friend"),TEXT("Grow stronger together")};
            const TCHAR* Steps[]={
                Pad?TEXT("Aim at a wild animal. Throw with ZR."):TEXT("Aim at a wild animal and left-click to throw your cube."),
                Pad?TEXT("Choose a friend with Up or Down. Left or Right sets a favorite."):TEXT("Choose a friend, then click a move or press 1 to 4."),
                TEXT("Throw onto open ground to summon. Recall brings them back."),
                TEXT("Travel together for XP. Helping in battle earns XP faster.")};
            for(int I=0;I<4;I++){
                int Y=83+I*94;
                Chip(-105,Y,52,52,TileBg);
                Type(FString::FromInt(I+1),-79,Y+24,25,Black,Amber,true);
                Type(Titles[I],-36,Y+8,23,Bold,Paper);
                Type(Steps[I],-36,Y+39,17,Regular,Dim);
            }
            Rect(-104,450,591,2,Green);
            Type(TEXT("Tap L for help. Hold L for moves. Fight to fill the gold bar."),-104,484,19,Semi,MintColor);
            return;
        }
        int Key=D.Collection[D.Chosen],Learned=FMath::Clamp(D.Lessons.FindRef(Key),0,3);
        Talents::Profile Kit(Key,P->Rank(Key));
        const bool Out=P->Partner==Key;
        const int XP=Kit.Level==20?100:int(D.Bond.FindRef(Key))%100;
        Habitat(Key,-114,2,168,162);
        Type(NameOf(Key),74,19,32,Black,Paper,false,-.8f);
        Type(FString::Printf(TEXT("#%03d"),Key%500+1),461,19,18,Semi,Dim,true);
        Type(FString::Printf(TEXT("%s    /    %s    /    %s    /    Power %d"),Talents::Element(Kit.Type),Kit.SizeName(),Kit.Trait(),Kit.Power),75,56,18,Bold,Amber);
        Type(FString::Printf(TEXT("Strong vs %s      Weak vs %s"),Talents::Element(Kit.Type+1),Talents::Element(Kit.Type+3)),75,85,18,Semi,Dim);
        Type(FString::Printf(TEXT("Level %d"),Kit.Level),75,124,21,Bold,Paper);
        Type(Kit.Level==20?FString(TEXT("MAX")):FString::Printf(TEXT("%d / 100 XP"),XP),442,124,17,Semi,MintColor,true);
        Rect(76,145,420,10,Green);Rect(76,145,4.2f*XP,10,MintColor);
        Type(TEXT("MOVES"),-114,191,17,Black,MintColor,false,2);
        Type(Pad?TEXT("Left or right for favorite"):TEXT("Pick a favorite"),-16,191,17,Semi,Dim);
        for(int I=0;I<4;I++){
            auto A=Bounds(20+I);
            bool Active=I==Learned;
            Chip(A.X,A.Y,A.W,A.H,Active?Green:P->Hover==20+I?Green:TileBg);
            if(Active)Rect(A.X,A.Y+5,5,A.H-10,MintColor);
            if(!Pad)Keycap(FString::FromInt(I+1),A.X+26,A.Y+25,false);
            Type(Kit.Name(I),A.X+(Pad?15:50),A.Y+24,21,Bold,Paper);
            if(Active)Type(TEXT("FAV"),A.X+A.W-32,A.Y+23,15,Black,MintColor,true,1);
            else Type(FString::Printf(TEXT("%ds"),Kit.Cool(I)),A.X+A.W-30,A.Y+24,16,Semi,Dim,true);
            for(int J=0;J<4;J++)Rect(A.X+14+J*14,A.Y+75,11,3,J<P->Mastery(Key,I)?Amber:Soft);
            FString Info=Kit.Info(I,P->Mastery(Key,I));
            if(!Active)Info.RemoveFromEnd(FString::Printf(TEXT("   /   %ds"),Kit.Cool(I)));
            float DetailSize=17;
            while(DetailSize>14 && Type(Info,0,0,DetailSize,Semi,Dim,false,0,true)>A.W-24)DetailSize-=.5f;
            Type(Info,A.X+14,A.Y+57,DetailSize,Semi,Active?Paper:Dim);
        }
        bool Rest=P->PetRest>0;
        Button(30,Rest?FString::Printf(TEXT("Resting   %ds"),FMath::CeilToInt(P->PetRest)):FString(Out?TEXT("Recall"):P->Partner>=0?TEXT("Switch friend"):TEXT("Summon")),Pad?TEXT("A"):TEXT("Y"),true,!P->CubeFlight&&!Rest);
        bool Attack=Learned<2 && !P->Survival;
        bool Ready=Out && !Attack && P->Remaining(Key,Learned)<=0;
        FString Action=FString::Printf(TEXT("Use %s"),Kit.Name(Learned));
        if(Out && Attack)Action=TEXT("Survive mode only");
        else if(Out && !Ready)Action=FString::Printf(TEXT("Ready in %ds"),FMath::CeilToInt(P->Remaining(Key,Learned)));
        Button(31,Action,Pad?TEXT("R"):TEXT("L"),false,Ready);
        if(P->Partner>=0 && !Out)Button(32,FString::Printf(TEXT("View active friend     %s   #%03d"),NameOf(P->Partner),P->Partner%500+1),Pad?TEXT("X"):TEXT("F"));
        else Type(Talents::Purpose(P->Stance(Key)),193,496,17,Semi,Dim,true);
        return;
        }
    }
    if(P->Menu==10){
        Frame(-492,-13,984,512);
        Type(TEXT("Machines"),-465,19,42,Black,Paper,false,-1.3f);
        BackHint(352,19);
        const TCHAR* Notes[]={TEXT("Turn every connected branch on or off."),TEXT("Join matching channels face to face."),TEXT("Build arms on the hub. Cap each end with spikes."),TEXT("Push one block ahead. Aim while off."),TEXT("Permanent blast. Stay 10 blocks away."),TEXT("Terrain returns after six seconds. Damage lasts."),TEXT("Check whether a wire has power."),TEXT("Aim while off. A wall stops the beam."),TEXT("Pin enemies in place. Resets itself."),TEXT("Set in a floor or cap the end of a motor arm.")};
        const TCHAR* Tips[]={TEXT("Use the switch to start or stop the machine."),TEXT("Use a wire to change its channel."),TEXT("Leave room for a full turn, including the corners."),TEXT("Add a motor next to it to repeat."),TEXT("Three second fuse. Nearby charges add power."),TEXT("Three second fuse. Stay 10 blocks away."),TEXT("Connect to a switch or a line of wire."),TEXT("Connect power to fire up to 24 blocks."),TEXT("Power makes it hold for longer."),TEXT("Attach to wood while the motor is off.")};
        for(int I=0;I<10;I++){
            float X=-465+188*(I%5),Y=60+127*(I/5);
            bool On=I==P->Choice;
            if(On)Y-=4;
            Chip(X,Y,179,118,On?Butter:TileBg);
            Type(FString::FromInt((I+1)%10),X+12,Y+18,16,Bold,On?Ink:Dim);
            Icon(Device(I),X+55,Y+8,69);
            Type(Name(Device(I)),X+89,Y+92,20,Bold,On?Ink:Paper,true);
        }
        int Picked=FMath::Clamp(P->Choice,0,9);
        Chip(-465,322,931,91,FLinearColor(.003f,.014f,.012f));
        Type(Name(Device(Picked)),-441,342,23,Black,Paper,false,-.45f);
        Type(Notes[Picked],-441,369,20,Regular,Dim);Type(Tips[Picked],-441,393,20,Regular,Dim);
        bool Arm=Picked==2||Picked==9;
        Icon(Arm?Rotor:Lever,199,339,54);Icon(Arm?Boards:Wire,289,339,54);
        Icon(Arm?Spikes:Picked<2?Beacon:Device(Picked),379,339,54);
        Label(TEXT(">"),271,364,1.f,Amber,true);Label(TEXT(">"),361,364,1.f,Amber,true);
        Label(P->PadActive?TEXT("D-pad    Select a part"):TEXT("Arrows   Select      1 - 0   Equip directly"),-465,449,.99f,Dim);
        Chip(210,424,255,52,Amber);Primary(TEXT("Equip"),337,449);
        return;
    }
    if(P->Menu==6 && D.Towns.Num()==4){
        Frame(-543,-12,1086,508);
        Label(TEXT("Villages & relics"),-511,36,1.72f,Paper);
        Label(P->PadActive?TEXT("A   Travel     B   Back"):TEXT("1 - 4   Travel     Esc   Back"),262,36,1.f,Dim);
        Label(TEXT("SETTLEMENT"),-418,62,.72f,MintColor);
        Label(TEXT("EXPEDITION"),-129,62,.72f,MintColor);
        bool Reports=!P->Visiting && P->SiegeId<0;
        Label(TEXT("RELIC"),Reports?107:154,62,.72f,MintColor);
        if(Reports)Label(TEXT("SCOUTS"),271,62,.72f,MintColor);
        Label(TEXT("POWER"),424,62,.72f,MintColor);
        const int Tiles[]={Coral,Ocean,Mint,Plum};
        for(int I=0;I<4;I++){
            int Y=77+70*I;
            bool Live=P->Living[I],Ally=P->Friendly(I),Party=P->RouteType[I]!=0 && Live;
            bool Dangerous=Party && P->Survival && !Ally;
            int V=D.Owners.IndexOfByPredicate([&](int Claim){return Claim%5==I+1;});
            FLinearColor Signal=Dangerous?FLinearColor(1,.34f,.18f):Ally?MintColor:Paper;
            Rect(-512,Y,1024,64,I==P->Hover?FLinearColor(.08f,.23f,.19f):TileBg);
            if(I==P->Hover)Rect(-512,Y,4,64,Amber);
            Label(FString::FromInt(I+1),-493,Y+32,1.f,Amber);Icon(Tiles[I],-470,Y+11,42);
            Label(P->TownName(I),-418,Y+19,1.07f,Paper);
            Label(Live?FString::Printf(TEXT("%d people   /   %s + %s"),D.Population[I],P->Present(2*I)?P->Career(2*I):TEXT("Vacant"),P->Present(2*I+1)?P->Career(2*I+1):TEXT("Vacant")):FString(TEXT("Ruins")),-418,Y+44,.78f,Dim);
            FString Task=!Party?TEXT("At home"):P->RouteType[I]==2?TEXT("Seeking a relic"):V>=0?TEXT("Relic guard"):TEXT("Hunting");
            if(P->RaidTarget>=0 && D.Round>0 && I==(D.Round-1)%4)Task=FString(TEXT("Raiding "))+P->TownName(P->RaidTarget);
            Label(Task,-129,Y+19,1.f,Signal);
            const TCHAR* Stance=Ally?TEXT("Friendly"):Dangerous?TEXT("Hostile"):!P->Survival?TEXT("Peaceful"):TEXT("Trade to befriend");
            Label(Party?FString::Printf(TEXT("%s   /   %d blocks away"),Stance,int(FVector::Dist2D(D.Feet,P->PatrolSite[I]))):FString(Stance),-129,Y+44,.83f,Dim);
            Label(V>=0?P->RelicName(V):TEXT("None"),Reports?107:154,Y+19,.88f,V>=0?Amber:Dim);
            Label(FString::Printf(TEXT("%d tamed"),D.Tamed[I]),Reports?107:154,Y+44,.82f,Dim);
            if(Reports){
                bool Active=D.ScoutTown==I && P->CanScout(I);
                Rect(254,Y+7,151,50,Active?MintColor:Ink);
                Label(!Live?TEXT("No scouts"):Active?TEXT("Following"):P->CanScout(I)?TEXT("Follow"):TEXT("Trade first"),329,Y+32,.89f,Active?Ink:Paper,true);
            }
            Label(FString::FromInt(P->Might(I)),450,Y+32,1.3f,Paper,true);
        }
        Label(FString::Printf(TEXT("Your relics    %d / 4      +%d%% attack     +%d%% armor"),D.Relics,D.Relics*25,D.Relics*6),0,381,1.f,Amber,true);
        if(D.Discoveries.Num()){
            auto E=D.Discoveries.Last();
            Label(FString::Printf(TEXT("%s   /   %s claimed the %s"),*P->StormName(E.Z),E.Y<0?TEXT("You"):P->TownName(E.Y),P->RelicName(E.X)),0,418,1.f,Paper,true);
        }else Label(TEXT("Look for a turquoise seal between two pillars beyond town."),0,418,.98f,Dim,true);
        if(Reports && P->SaveIssue.IsEmpty())Label(P->PadActive?TEXT("Select a scout report to track one route in Survive"):TEXT("Shift + 1-4   /   Follow one trade partner's route in Survive"),0,458,.87f,Dim,true);
        else Label(P->SaveIssue,0,458,.95f,Amber,true);
        return;
    }
    if(P->Menu>=6)
    {
        Frame(-375,0,750,480);
        Rect(-375,0,750,5,MintColor);
        bool Towns=P->Menu==6;
        if(P->Menu==7)
        {
            int Id=P->Neighbor,I=Id/2;
            Label(FString(P->Citizen(Id))+TEXT("    /    ")+P->TownName(I),-340,40,1.5f,Paper);
            Label(FString::Printf(TEXT("%s   /   %s     -     %s"),P->Career(Id),P->Duty(Id),
                MILES_SOURCE_EDITION?TEXT("Village council"):TEXT("Local AI, keep personal details private")),-340,77,.95f,Dim);
            Rect(-341,105,682,148,TileBg);
            Label(P->Question.IsEmpty()?(MILES_SOURCE_EDITION?TEXT("Ask about trade or request a treaty."):TEXT("Ask about village life, creatures or building.")):P->Question.Left(66),-324,127,.95f,Amber);
            FString Line=P->Waiting?TEXT("Thinking..."):P->Answer;
            bool Council=!P->Visiting && D.Season>=480 && !(D.Treaties&(1<<I));
            if(Council){
                Rect(-340,209,680,41,MintColor);
                Label(P->PadActive?TEXT("X   Request peace"):TEXT("F2   Request peace"),0,229,1.f,Ink,true);
            }
            for(int N=0;N<(Council?2:4) && Line.Len();N++){
                int Cut=FMath::Min(61,Line.Len());
                if(Cut<Line.Len()){int Space=Line.Left(Cut).Find(TEXT(" "),ESearchCase::CaseSensitive,ESearchDir::FromEnd);if(Space>30)Cut=Space;}
                Label(Line.Left(Cut),-324,158+N*24,.92f,Paper);
                Line=Line.Mid(Cut).TrimStart();
            }
            Rect(-340,270,552,56,TileBg);Rect(225,270,115,56,MintColor);
            Label(P->InputLine.Right(46)+TEXT("_"),-326,298,.98f,Paper);
            Label(TEXT("Enter"),282,298,1.f,Ink,true);
            Rect(-340,358,680,51,TileBg);
            Label(FString::Printf(TEXT("Trade   /   %s      Stock %d     Favor %d"),P->Offer(I),D.Supplies[I],D.Favor[I]),0,384,1.f,MintColor,true);
        }
        else
        {
            Label(Towns?TEXT("THE FOUR VILLAGES"):TEXT("HOME  /  FURNISHINGS"),-340,41,1.45f,Paper);
            Label(Towns?TEXT("Choose to travel"):TEXT("Choose to equip"),335-151,41,1.f,Dim);
            int Tiles[]={Coral,Ocean,Mint,Plum};

            const TCHAR* Uses[]={TEXT("X   Set home or sleep at night"),TEXT("X   Store supplies     Shift + X   Collect"),TEXT("Oak worktop"),TEXT("Red cushion"),TEXT("A library for the fortress")};
            for(int I=0;I<(Towns?D.Towns.Num():5);I++){
                int Y=77+I*70;
                Rect(-340,Y,680,64,I==P->Hover?FLinearColor(.05f,.19f,.17f):TileBg);
                Label(FString::FromInt(I+1),-323,Y+32,1.f,Amber);Icon(Towns?Tiles[I]:Bed+I,-292,Y+9,46);
                Label(Towns?P->TownName(I):Name(Bed+I),-222,Y+32,1.1f,Paper);
                if(Towns){
                    Label(!P->Living[I]?FString(TEXT("No active jobs")):FString(P->Present(2*I)?P->Career(2*I):TEXT("Vacant"))+TEXT(" + ")+(P->Present(2*I+1)?P->Career(2*I+1):TEXT("Vacant")),-39,Y+20,.78f,MintColor);
                    Label(FString::Printf(TEXT("%d tamed   /   %d relics"),D.Tamed[I],(D.Owners.Contains(I+1)||D.Owners.Contains(I+6))?1:0),-39,Y+43,.8f,Amber);
                }else Label(Uses[I],-39,Y+32,.95f,MintColor);
                if(Towns){
                    Label(FString::Printf(TEXT("%d people   /   %d power"),P->Living[I]?D.Population[I]:0,P->Might(I)),146,Y+20,.82f,Dim);
                    Label(!P->Living[I]?TEXT("Ruins"):P->Friendly(I)?TEXT("Friendly"):TEXT("Trade to befriend"),146,Y+43,.8f,Amber);
                }
            }
            if(Towns){
                Label(FString::Printf(TEXT("%d / 4 relics    +%d%% attack    +%d%% armor"),D.Relics,D.Relics*25,D.Relics*6),0,382,1.f,Amber,true);
                Label(TEXT("Search beyond town for a turquoise seal between two pillars"),0,415,.89f,Paper,true);
            }else {Rect(-340,429,680,40,MintColor);Label(TEXT("Machines and power"),0,449,1.f,Ink,true);}
        }
        Label(P->SaveIssue,0,451,.91f,Amber,true);
        return;
    }
    if(P->Menu==4)
    {
        DrawRect(FLinearColor(0,0,0,.45f),0,0,L.W,L.H);
        Frame(-460,-18,920,516);
        Rect(-460,-18,920,4,MintColor);
        Label(TEXT("Field workshop"),-435,22,1.5f,Paper);
        Label(TEXT("Select a recipe or build your own pattern"),-128,24,1.f,Dim);
        int Result=P->Match();
        FLinearColor Highlight(.055f,.19f,.17f);
        for(int I=0;I<Plans;I++)
        {
            float Y=63+27*I;
            Rect(-435,Y,236,27,I==Result?Highlight:P->Hover==I?Ink:TileBg);
            if(I==Result)Rect(-435,Y,4,27,MintColor);
            Label(FString::FromInt(I+1),-420,Y+13,.86f,Amber);
            Label(Book[I].Title,-396,Y+13,.89f,I==Result?MintColor:Paper);
            if(P->Own(I))Label(TEXT("Made"),-245,Y+13,.72f,MintColor);
        }
        int Mats[]={0,Cedar,Granite,Needles,Plum,Copper,Ruby};
        int Stock[]={0,D.Wood,D.Stone,D.Fiber,D.Shards,D.Metal,D.Gems};
        const TCHAR* Titles[]={TEXT(""),TEXT("Wood"),TEXT("Stone"),TEXT("Fiber"),TEXT("Shards"),TEXT("Copper"),TEXT("Ruby")};
        for(int I=1;I<=6;I++)
        {
            float X=-165+95*(I-1);
            Rect(X,63,91,58,P->Paint==I?Highlight:TileBg);
            if(P->Paint==I)Rect(X,118,91,3,MintColor);
            Icon(Mats[I],X+2,78,26);
            Label(Titles[I],X+31,80,.76f,Paper);
            int Need=Result<0?0:Book[Result].Cost(I);
            Label(Need?FString::Printf(TEXT("%d / %d"),Stock[I],Need):FString::FromInt(Stock[I]),X+31,102,.76f,Stock[I]<Need?Amber:MintColor);
        }
        for(int J=0;J<9;J++)
        {
            float X=-165+76*(J%3),Y=153+76*(J/3);
            Rect(X,Y,72,72,P->Hover==20+J?Highlight:TileBg);
            if(P->Grid[J])Icon(Mats[P->Grid[J]],X+7,Y+7,58);
        }
        Rect(-165,391,224,41,TileBg);
        Label(TEXT("Clear grid   [Del]"),-53,411,.94f,Dim,true);
        Label(TEXT(">"),97,264,1.9f,MintColor,true);
        Rect(136,153,274,168,TileBg);
        if(Result>=0)
        {
            int Preview[]={Count+Blade,Count+Lance,Count+Bow,Boards,Marble,Slate,Copper,Ruby,Plum,Count+Hammer,Count+Volley,Ruby,Gold,Count+Staff};
            Icon(Preview[Result],236,165,74);
            Label(Book[Result].Title,273,258,1.15f,Paper,true);
            Label(Book[Result].Benefit,273,292,.91f,MintColor,true);
            bool Can=!P->Own(Result)&&P->Affordable(Result);
            Rect(136,332,274,50,Can?MintColor:TileBg);
            Label(P->Own(Result)?TEXT("Already crafted"):Can?TEXT("Craft   [Enter]"):TEXT("Gather more materials"),273,357,1,Can?Ink:Amber,true);
        }
        else Label(TEXT("No matching recipe"),273,237,1,Dim,true);
        Label(TEXT("Mine copper below 0, ruby below -28"),273,410,.79f,Amber,true);
        Label(TEXT("Defeat creatures for wild shards"),273,432,.79f,Dim,true);
        Label(TEXT("Click recipe       Left click   Place       Right click   Clear cell       Enter   Craft       C   Resume"),0,464,.93f,Paper,true);
        return;
    }
    if(P->Menu==2)
    {
        Frame(36,-24,496,544);
        Rect(36,-24,496,4,MintColor);
        Label(TEXT("Scout workshop"),64,14,1.65f,Paper);
        Label(TEXT("Type a theme, then hit Enter"),64,50,.87f,MintColor);
        Rect(64,72,438,46,TileBg);
        Label(P->Prompt.IsEmpty()?TEXT("Try  blue space pilot  or  forest fox"):P->Prompt+TEXT("_"),78,95,1,P->Prompt.IsEmpty()?Dim:Paper);
        static const TCHAR* Fields[]={TEXT("Headgear"),TEXT("Jacket"),TEXT("Trim"),TEXT("Face"),TEXT("Pack")};
        static const TCHAR* Hats[]={TEXT("Ranger"),TEXT("Pilot"),TEXT("Fox"),TEXT("Crown"),TEXT("Corsair")};
        static const TCHAR* Packs[]={TEXT("None"),TEXT("Trail"),TEXT("Jet"),TEXT("Wings")};
        static const TCHAR* Colors[]={TEXT("Ember"),TEXT("Fern"),TEXT("Blue"),TEXT("Gold"),TEXT("Cream"),TEXT("Aqua"),TEXT("Steel"),TEXT("Violet"),TEXT("Rose"),TEXT("Ink")};
        for(int I=0;I<5;I++)
        {
            float Y=136+46*I;
            int K=D.Style[I];
            Label(Fields[I],66,Y+20,1,Dim);
            Label(I==0?FString(Hats[K]):I==4?FString(Packs[K]):I==3?FString::FromInt(K+1):FString(Colors[K]),379,Y+20,1,Paper,true);
            for(int J=0;J<2;J++)
            {
                float X=J?456:265;
                Rect(X,Y,44,39,P->Hover==50+2*I+J?MintColor:TileBg);
                Label(J?TEXT(">"):TEXT("<"),X+22,Y+19,1.1f,P->Hover==50+I*2+J?Ink:Paper,true);
            }
        }
        Rect(64,382,438,52,P->Hover==70?Paper:MintColor);
        Label(TEXT("Generate outfit"),283,408,1.11f,Ink,true);
        Label(TEXT("F4    /    Wear and return"),283,469,1,P->Hover==99?MintColor:Paper,true);
        Rect(-430,501,298,36,Ink);
        Label(TEXT("Hold right mouse and drag to turn"),-281,519,.87f,Paper,true);
        return;
    }
    if(P->Menu==1)
    {

        Frame(-320,-8,640,496);Rect(-320,-8,640,4,MintColor);
        Label(TEXT("Block library"),-286,30,1.52f,Paper);
        Label(TEXT("28     /     UNLIMITED"),-286,64,.79f,MintColor);
        Label(TEXT("X"),288,32,1.1f,P->Hover==99?MintColor:Dim,true);
        for(int I=0;I<27;I++)Slot(I+1,I%9,92+64*(I/9),P->Hover==I+1,false);
        int Preview=P->Hover>0&&P->Hover<Count?P->Hover:D.Bar[D.Slot];
        bool TargetFocus=P->Hover==Practice;
        Chip(-286,289,188,49,TargetFocus?Amber:TileBg);
        Icon(Practice,-278,294,38);
        Label(TEXT("Practice target"),-233,313,.94f,TargetFocus?Ink:Paper);
        Label(Name(Preview),-78,302,.96f,MintColor);
        Label(P->Swap>=0?TEXT("Select a slot to swap"):TEXT("Click to equip   /   Hover + 1-9 to assign"),-78,326,.83f,Dim);
        Label(TEXT("Select two slots to swap    /    E to return"),0,454,.9f,Paper,true);
    }
    const float BarY=P->Menu?356:BarTop;
    if(!P->Menu)
    {
        if(P->TrayTime>0 || P->Help)Tabs(BarY-49);
        Chip(-296,BarY-6,592,75,Ink);
        float Y=-L.Top/S+28, X=-C/S+32;
        if(P->SiegeId>=0){
            const auto& Trial=Trials[P->SiegeId];
            const float Duration=P->WaveNo?Trial.Seconds:Trial.Build;
            const float Remaining=FMath::Clamp(P->RoundTime/Duration,0.f,1.f);
            const auto Accent=P->RoundTime<=10?FLinearColor(1,.27f,.12f):P->WaveNo?Amber:MintColor;
            // Use the simulation clock so the transition freezes with the challenge.
            if(P->HostPaused || P->FallenScout()){
                Chip(-236,42,472,52,Ink);
                Type(P->HostPaused?TEXT("Host paused the challenge"):P->WaveNo==Trial.Waves?TEXT("Out   /   Cheer on your team!"):TEXT("Out   /   Return next wave"),0,67,24,Black,Amber,true);
            }else if(P->RallyTime>0){
                float Pop=FMath::SmoothStep(0.f,.15f,1.25f-P->RallyTime)*FMath::SmoothStep(0.f,.22f,P->RallyTime);
                if(Pop>.01f){
                    Chip(-218*Pop,110-47*Pop,436*Pop,94*Pop,Ink);
                    for(int Side:{-1,1})for(int J=0;J<3;J++)
                        Rect(Side*(236+J*21)*Pop-6,104,12,12,J?Amber:MintColor);
                    Type(P->WaveNo==Trial.Waves?TEXT("FINAL ASSAULT"):TEXT("LET'S GO!"),0,108,(P->WaveNo==Trial.Waves?44:60)*Pop,Black,Amber,true,1.5f);
                }
            }else if(!P->WaveNo && P->RoundTime>0 && P->RoundTime<=10 && !P->Help && P->Proclamation<=0){
                static constexpr uint8 Glyph[10][7]={
                    {14,27,27,27,27,27,14},{4,12,28,12,12,12,31},
                    {14,27,3,6,12,24,31},{30,3,3,14,3,3,30},
                    {6,14,30,22,31,6,6},{31,24,24,30,3,3,30},
                    {14,24,24,30,27,27,14},{31,3,6,6,12,12,12},
                    {14,27,27,14,27,27,14},{14,27,27,15,3,3,14}
                };
                const int Beat=FMath::CeilToInt(P->RoundTime);
                const float Age=Beat-P->RoundTime;
                const float Pulse=1-FMath::SmoothStep(.19f,.55f,Age);
                const float Unit=(Beat<=3?52.f:48.f)+4*Pulse;
                const FLinearColor Gold=Beat<=3?FLinearColor(1,.22f,.055f):Amber;
                if(P->Celebration<=0){
                    Chip(-113,-12,226,44,Ink);
                    Type(!P->WaveNo?TEXT("FIRST WAVE IN"):P->WaveNo<Trial.Waves?TEXT("NEXT WAVE IN"):TEXT("VICTORY IN"),0,9,20,Black,Gold,true,1.5f);
                }
                // Break the outgoing numeral apart as the new pieces land.
                for(int Pass=0;Pass<2;Pass++){
                    int Number=Beat+1-Pass;
                    if(Number>10 || (!Pass && Age>.26f))continue;
                    int Columns=Number==10?11:5;
                    for(int Row=0;Row<7;Row++)for(int Col=0;Col<Columns;Col++){
                        int Digit=Columns==5?Number:(Col<5?1:0);
                        if(Col==5 || !(Glyph[Digit][Row] & (16>>(Col%6))))continue;
                        int Hash=(Row*73+Col*37+Number*17)%101;
                        float Fly=Pass?1-FMath::SmoothStep(.0008f*Hash,.18f+.0008f*Hash,Age):FMath::SmoothStep(0.f,.26f,Age);
                        float Alpha=1-Fly;
                        if(Alpha<.01f)continue;
                        float CubeWidth=(Unit-2)*(.3f+.7f*Alpha);
                        float Left=(Col-Columns/2)*(Unit+Fly*57)+Fly*(Hash-50)*3-CubeWidth*.5f;
                        float Top=236+(Row-3)*(Unit+Fly*30)+Fly*(Pass?-1:1)*(80+Hash)-CubeWidth*.5f;
                        float Edge=CubeWidth*.11f;
                        auto Face=Gold*(1.f-.08f*Row);
                        Face.A=Alpha*.72f;
                        Rect(Left-2,Top-2,CubeWidth+4,CubeWidth+Edge+4,FLinearColor(.012f,.022f,.018f,.35f*Alpha));
                        Rect(Left,Top+CubeWidth,CubeWidth,Edge,FLinearColor(.34f,.067f,.012f,.85f*Alpha));
                        Rect(Left,Top,CubeWidth,CubeWidth,Face);
                        Rect(Left,Top,CubeWidth,Edge,FLinearColor(1,.86f,.46f,.85f*Alpha));
                        Rect(Left,Top+Edge,Edge,CubeWidth-Edge,FLinearColor(1,.74f,.24f,.42f*Alpha));
                    }
                }
                for(int Side : {-1,1})for(int I=0;I<24;I++){
                    float T=FMath::Frac(Age+I*.413f);
                    float Spark=(5+I%4*3)*FMath::Sin(PI*T);
                    Rect(Side*(160+350*T),235+((I*71)%301-150)*(1+T),Spark,Spark,Gold);
                }
                if(P->TrayTime<=0)for(int I=0;I<10;I++){
                    Rect(-114+23*I,442,22,12,Ink);
                    if(I<Beat)Rect(-112+23*I,444,18,8,Gold);
                }
            }
            Chip(X,Y,278,64,Ink);
            Type(PhaseName(),X+15,Y+24,21,Bold,Paper);
            float Pulse=P->WaveNo && P->RoundTime<=10?4*FMath::Frac(FMath::Max(0.f,P->RoundTime)):0;
            Type(TimeLeft(),X+218,Y+23,29+Pulse,Black,Accent,true);
            Rect(X+15,Y+45,248,5,TileBg);
            Rect(X+15,Y+45,248*Remaining,5,Accent);
            if(!P->Help){
                float Row=Y+((P->Hosting || P->Visiting || FVector::Dist(D.Feet,P->Fort)>25)?107:69);
                FLinearColor Hot(1,.24f,.11f);
                auto Tint=P->HeartHP<=35 || P->HeartFlash>0?Hot:MintColor;
                Chip(X,Row,278,72,Ink);
                const uint8 Rows[]={54,127,127,62,28,8};
                for(int J=0;J<6;J++)for(int K=0;K<7;K++)if(Rows[J]&(1<<K))Rect(X+14+3*K,Row+10+3*J,3,3,Hot);
                Type(TEXT("Fort Heart"),X+44,Row+18,18,Bold,Paper);
                Type(FString::Printf(TEXT("%d / 100"),P->HeartHP),X+220,Row+18,17,Bold,Tint,true);
                Rect(X+15,Row+33,248,5,TileBg);Rect(X+15,Row+33,2.48f*P->HeartHP,5,Tint);
                bool Near=FVector::Dist(D.Feet,P->Fort)<=3;
                FString Hint=P->Patches==0?TEXT("Repairs spent this wave"):P->RepairWait>0?FString::Printf(TEXT("Repair in %ds"),FMath::CeilToInt(P->RepairWait)):
                    FString::Printf(TEXT("%s   /   %d repairs"),Near?(P->PadActive?TEXT("Minus, then L"):TEXT("J  Repair")):TEXT("Repair at heart"),P->Patches);
                Type(Hint,X+15,Row+54,16,Semi,Dim);
                Row+=77;
                if(P->WaveNo>0){
                    static const TCHAR* Roles[]={TEXT(""),TEXT("Ram"),TEXT("Climber"),TEXT("Digger"),TEXT("Blast"),TEXT("Hunter"),TEXT("Heart strike")};
                    bool Warn=P->BreachLeft>0;
                    auto Direction=Warn?P->BreachAt-D.Feet:P->RaidPoint(38)-P->Fort;
                    double Bearing=FMath::DegreesToRadians(Direction.Rotation().Yaw-D.Look.Yaw);
                    Chip(X,Row,278,37,Ink);
                    for(int J=0;J<5;J++)for(int K=0;K<=J;K++){
                        if(K>0 && K<J && !(J%2==0 && K==J/2))continue;
                        double A=(2*K-J)*2,B=(J-2)*4;
                        Rect(X+24+A*FMath::Cos(Bearing)-B*FMath::Sin(Bearing),Row+17+A*FMath::Sin(Bearing)+B*FMath::Cos(Bearing),3,3,Warn?Hot:Amber);
                    }
                    FString Text=Warn?FString::Printf(TEXT("%s   /   %.1fs"),Roles[P->BreachKind],P->BreachLeft):P->Pincer()?TEXT("Attack on all sides"):P->WaveNo==Trial.Waves?TEXT("Final assault"):TEXT("Attack direction");
                    if(P->Pincer() && !Warn){
                        for(int J=0;J<3;J++)for(int K=0;K<3;K++){
                            float A=Bearing+(J+1)*PI*.5;
                            Rect(X+23+(6+3*K)*FMath::Sin(A),Row+17-(6+3*K)*FMath::Cos(A),3,3,Hot);
                        }
                    }
                    Type(Text,X+46,Row+18,17,Bold,Warn?Hot:Amber);Row+=42;
                }
                if(P->BrokenTraps.Num()){
                    Chip(X,Row,278,35,Ink);
                    FVector Offset=FVector(*P->BrokenTraps.CreateConstIterator())+FVector(.5)-D.Feet;
                    for(auto Q:P->BrokenTraps){
                        FVector To=FVector(Q)+FVector(.5)-D.Feet;
                        if(To.SizeSquared()<Offset.SizeSquared())Offset=To;
                    }
                    double Turn=FRotator::NormalizeAxis(Offset.Rotation().Yaw-D.Look.Yaw);
                    const TCHAR* Dir=FMath::Abs(Turn)<45?TEXT("ahead"):FMath::Abs(Turn)>135?TEXT("behind"):Turn<0?TEXT("left"):TEXT("right");
                    Type(FString::Printf(TEXT("Trap off   %d %s   /   %s reset"),FMath::RoundToInt32(Offset.Size()),Dir,P->PadActive?TEXT("A"):TEXT("X")),X+14,Row+17,16,Semi,Amber);
                }
            }
            if(!P->Help && FVector::Dist(D.Feet,P->Fort)>25){
                Chip(X,Y+68,278,34,Ink);
                Type(TEXT("Return to your fort"),X+139,Y+84,18,Bold,Amber,true);
            }else if(!P->Help && (P->Hosting || P->Visiting)){
                Chip(X,Y+68,278,34,Ink);
                Type(FString::Printf(TEXT("Co-op   %d / 8     Threat  +%d%s"),P->SiegePlayers,P->SiegeBoost(),P->SiegeBoost()==3?TEXT(" MAX"):TEXT("")),X+139,Y+84,17,Bold,MintColor,true);
            }
        }else{
            Chip(X,Y,190,46,Ink);
            if(P->Night()){
                Rect(X+15,Y+15,6,14,Paper);Rect(X+18,Y+12,6,3,Paper);
                Rect(X+20,Y+25,6,6,Paper);Rect(X+23,Y+28,8,5,Paper);Rect(X+30,Y+26,4,5,Paper);
                Rect(X+29,Y+12,2,8,Butter);Rect(X+26,Y+15,8,2,Butter);
            }else{
                for(int I=0;I<8;I++){
                    float Angle=I*PI*.25f;
                    Rect(X+23+11*FMath::Cos(Angle),Y+20+11*FMath::Sin(Angle),3,3,Amber);
                }
                Rect(X+19,Y+16,11,11,Amber);
            }
            int Minutes=int(D.Hour*60);
            Type(FString::Printf(TEXT("%02d:%02d"),Minutes/60,Minutes%60),X+46,Y+22,20,Semi,Paper);
            Rect(X+100,Y+12,2,19,TileBg);
            Type(P->Survival?TEXT("Survive"):TEXT("Explore"),X+112,Y+22,20,Semi,Paper);
        }
        if(P->Survival && !P->Help && P->CanScout(D.ScoutTown)){
            int I=D.ScoutTown;
            bool Out=P->RouteType[I]!=0;
            FVector Gap=(Out?P->PatrolEnd[I]:FVector(D.Towns[I]))-D.Feet;
            double Turn=FRotator::NormalizeAxis(Gap.Rotation().Yaw-D.Look.Yaw);
            const TCHAR* Dir=FMath::Abs(Turn)<18?TEXT("ahead"):FMath::Abs(Turn)>145?TEXT("behind"):Turn<0?TEXT("left"):TEXT("right");
            const TCHAR* Goal=!Out?TEXT("Home"):P->RouteType[I]==2?TEXT("Relic trail"):P->RouteType[I]==3?TEXT("Guard route"):TEXT("Hunt");
            Chip(X,Y+52,289,57,Ink);
            Type(FString::Printf(TEXT("%s   /   %s"),P->TownName(I),Goal),X+13,Y+69,16,Bold,MintColor);
            Type(Gap.Size2D()<5?FString(TEXT("Destination reached")):FString::Printf(TEXT("%d blocks %s"),FMath::RoundToInt32(Gap.Size2D()),Dir),X+13,Y+91,16,Semi,Paper);
        }
        if(D.ShowSteps && D.StepsDone!=63 && !P->Help && !P->Visiting && P->SiegeId<0 && !P->Survival){
            const TCHAR* Actions[]={TEXT("Break grass with left click"),TEXT("Right click to place a block"),
                TEXT("Aim at an animal and press Z"),TEXT("K   /   Choose a village to visit"),
                TEXT("Power a motor with a switch"),TEXT("Place a lantern for nightfall")};
            int Next=0;
            while(Next<6 && (D.StepsDone&(1<<Next)))Next++;
            if(Next<6){
                Chip(X,Y+54,302,81,Ink);
                Type(TEXT("FIRST STEPS"),X+13,Y+71,14,Bold,Amber);
                for(int J=0;J<6;J++)Rect(X+160+21*J,Y+68,16,6,(D.StepsDone&(1<<J))?MintColor:TileBg);
                const TCHAR* PadActions[]={TEXT("ZR   Break a grass block"),TEXT("ZL   Place a block"),TEXT("Down   /   Catch a companion"),TEXT("Minus, Left   /   Visit a village"),TEXT("Switch beside motor. A to power."),TEXT("Place a lantern with ZL")};
                Type(P->PadActive?PadActions[Next]:Actions[Next],X+13,Y+96,17,Semi,Paper);
                Type(P->PadActive?TEXT("Plus   /   Settings & more to hide"):Next==4?TEXT("Tab to machines. Place both touching. X on switch."):
                    Next==5?TEXT("Tab to blocks. Pick a lantern with F6."):TEXT("Esc   /   Settings & more to hide"),X+13,Y+119,12,Semi,Dim);
            }
        }
        Chip(C/S-151,Y,119,46,Ink);
        Chip(C/S-144,Y+8,42,28,TileBg);
        Type(P->PadActive?TEXT("+"):TEXT("Esc"),C/S-123,Y+22,16,Bold,Paper,true);
        Type(TEXT("Menu"),C/S-95,Y+22,20,Semi,Paper);
        if(P->SiegeId>=0 && P->WaveNo && !P->Help && !P->FallenScout()){
            float AX=C/S-286,AY=Y+53;
            int Patient=-1,Lowest=100;
            for(int I=0;I<8;I++){
                if(!(P->ActiveMask&(1<<I)) || (P->DownMask&(1<<I)))continue;
                int HP=I==P->ScoutId?FMath::CeilToInt(P->Health):P->ScoutHP[I];
                if(HP>0 && HP<Lowest){Lowest=HP;Patient=I;}
            }
            bool Waiting=P->AidWait>0;
            Chip(AX,AY,254,69,Ink);
            Rect(AX+13,AY+11,6,18,MintColor);Rect(AX+7,AY+17,18,6,MintColor);
            Type(TEXT("Field aid"),AX+34,AY+20,18,Bold,Paper);
            FString Key=Waiting?FString::Printf(TEXT("%ds"),FMath::CeilToInt(P->AidWait)):FString(P->PadActive?TEXT("Minus + Up"):TEXT("F"));
            Type(Key,AX+192,AY+20,16,Bold,Waiting?Dim:Amber,true);
            FString Need=Patient>=0?FString::Printf(TEXT("Scout %d    %d HP   /   range 8"),Patient+1,Lowest):FString(TEXT("Heal + reset traps   /   range 8"));
            Type(Need,AX+12,AY+45,15,Semi,Patient>=0?Amber:Dim);
            Rect(AX+12,AY+59,230,3,TileBg);
            Rect(AX+12,AY+59,230*(1-P->AidWait/14),3,MintColor);
        }
        FLinearColor Danger(1,.23f,.14f);
        if(P->Survival)
        {
            Chip(-117,Y,234,32,Ink);
            Rect(-104,Y+13,208,5,TileBg);
            Rect(-104,Y+13,208.f*FMath::Clamp(P->Health*.01f,0.f,1.f),5,FLinearColor(1,.045f,.055f));
            if(P->Flash>0)DrawRect(FLinearColor(1,.08f,.03f,P->Flash*.55f),0,0,L.W,L.H);
        }
        if(P->Survival || P->TargetTime>0)
        {
            bool Dodge=P->Survival && P->Threat>=0 && P->Herd[P->Threat].Windup>0;
            int Id=Dodge?P->Threat:P->TargetTime>0?P->LastHit:P->Threat;
            if(Id>=0)
            {
                auto& Animal=P->Herd[Id];
                Rect(-117,Y+37,234,40,Ink);
                Label(FString::Printf(TEXT("%s   %s   %d HP"),P->Family(Animal.Kind),Talents::Element(Talents::Affinity(Animal.Kind*500)),Animal.Health),0,Y+53,.77f,Paper,true);
                Rect(-104,Y+66,208,5,TileBg);
                Rect(-104,Y+66,208.f*FMath::Clamp(float(Animal.Health)/Animal.MaxHealth(),0.f,1.f),5,Amber);
            }
            if(Dodge || (P->Survival && P->Grace>1))
            {
                Rect(-90,178,180,32,Ink);
                Label(Dodge?FString(P->Herd[Id].Kind==18?TEXT("DODGE   /   HOWL"):P->Herd[Id].Kind==12?TEXT("BLAST!   RUN"):TEXT("DODGE!")):FString::Printf(TEXT("Safe   /   %ds"),FMath::CeilToInt(P->Grace)),0,194,1.1f,Dodge?Danger:MintColor,true);
            }
        }
        if(P->Equipped && P->Help)
        {
            Y+=39;
            const TCHAR* Tips[]={TEXT("Mine a line of rock"),TEXT("Chop a stack of logs"),TEXT("Dig a wide path"),TEXT("Slash wildlife"),TEXT("Thrust at wildlife"),TEXT("Hold to draw, release to fire"),TEXT("Hold to fire violet beams"),TEXT("Heavy strike   /   slow recovery"),TEXT("Draw to fire three arrows")};
            Rect(C/S-287,Y,267,58,Ink);
            const TCHAR* Tip=Tips[P->Gear];
            if(P->Survival && P->Gear==Blade)Tip=P->Own(Fang)?TEXT("Swing   /   44 damage"):TEXT("Swing   /   35 damage");
            if(P->Survival && P->Own(Forge) && P->Gear==Blade)Tip=P->Own(Fang)?TEXT("Ruby edge   /   66 damage"):TEXT("Ruby edge   /   53 damage");
            if(P->Survival && P->Gear==Lance)Tip=P->Own(Fang)?TEXT("2H   /   55 damage"):TEXT("2H   /   44 damage");
            if(P->Survival && P->Gear==Hammer)Tip=P->Own(Fang)?TEXT("2H   /   131 damage"):TEXT("2H   /   105 damage");
            if(P->Survival && P->Gear==Bow)Tip=P->Own(Fang)?TEXT("Draw   /   19 - 75 damage"):TEXT("Draw   /   15 - 60 damage");
            Label(Tip,C/S-274,Y+17,.95f,MintColor);
            int Max=P->Capacity(P->Gear),Left=Max-D.Wear.FindRef(P->Gear);
            Rect(C/S-287,Y+62,267,31,Ink);
            if(!P->Survival)Label(P->HeavyGrip()?(P->PadActive?TEXT("Two hands   /   ZL   Brace"):TEXT("Two hands   /   R   Brace")):P->PadActive?TEXT("Unlimited gear    ZL   Shield"):TEXT("Unlimited gear    R   Shield"),C/S-274,Y+77,.86f,MintColor);
            else Label(FString::Printf(TEXT("%s    %d / %d    J  Repair"),TierName(P->ToolTier(P->Gear)),Left,Max),C/S-274,Y+77,.86f,Left>Max/5?Paper:Danger);

            if(P->Survival && P->Gear==Pick)
            {
                Rect(C/S-287,Y+97,267,31,Ink);
                const TCHAR* Upgrade[]={TEXT(""),TEXT(""),TEXT("U   Upgrade   /   3 deep copper"),TEXT("U   Upgrade   /   3 deep rubies"),TEXT("U   Upgrade   /   6 rubies + 4 shards"),TEXT("Star pick   /   Max tier")};
                Label(Upgrade[FMath::Clamp(D.PickTier,2,5)],C/S-274,Y+112,.84f,Amber);
            }
            Label(FString::Printf(TEXT("Score   %d       /       Q   Build"),P->Hits),C/S-274,Y+40,.83f,Paper);
            Y-=39;
        }
        if(P->Drawing)
            {
                Rect(-48,264,96,9,Ink);
                Rect(-46,266,92*P->Charge,5,P->Charge>=1?Amber:MintColor);
            }
        if(P->Survival && P->Help)
        {
            if(P->SiegeId>=0)Y+=30;
            Rect(X,Y+39,412,52,Ink);
            Label(FString::Printf(TEXT("C  Craft    Wood %d    Stone %d    Fiber %d    Shards %d"),D.Wood,D.Stone,D.Fiber,D.Shards),X+13,Y+53,.91f,MintColor);
            Label(FString::Printf(TEXT("Armor  %d%%      %s"),P->Protection(),P->HeavyGrip()?(P->PadActive?TEXT("ZL   Brace 35%"):TEXT("R   Brace 35%")):P->Own(Shield)?(P->Blocking?TEXT("GUARDING"):P->PadActive?TEXT("ZL   Raise shield"):TEXT("R   Raise shield")):TEXT("Craft a shield to guard")),X+13,Y+76,.86f,Amber);
            Y+=56;
        }
        if(P->Help && P->PadActive){
            Frame(-295,36,590,366);
            Label(TEXT("SWITCH    /    Quick actions"),-266,73,1.3f,Amber);
            const TCHAR* Lines[]={P->SiegeId>=0?TEXT("Up     Field aid"):TEXT("Up     Fly or walk"),TEXT("Down     Return home"),TEXT("Left     Villages"),TEXT("Right     Furniture"),TEXT("L     Repair"),TEXT("R     Upgrade"),TEXT("X     Summon"),TEXT("Y     Companion move"),TEXT("A     Start wave early"),TEXT("B     Close")};
            for(int I=0;I<10;I++)Label(Lines[I],-262+270*(I%2),124+39*(I/2),.94f,Paper);
            Label(TEXT("ZR  Mine / fight     ZL  Place / guard     L / R  Cycle slots"),0,331,.94f,MintColor,true);
            Label(TEXT("B  Jump     X  Camera / descend     Left stick click  Sprint"),0,367,.9f,MintColor,true);
        }
        else if(P->Help)
        {
            Y+=70;
            Rect(X,Y+42,267,317,Ink);
            const TCHAR* Shortcuts[]={TEXT("E   Blocks      Q   Gear      R   Guard"),TEXT("C   Craft in Survive      J   Repair"),TEXT("X   Use or speak      I   Furniture"),TEXT("Tab   Cycle      F6   Inventory"),TEXT("K   Villages & relics     N   Worlds"),TEXT("Z   Catch      Y   Summon"),TEXT("O   Companions      L   Move"),TEXT("F4   Outfit      G   Change mode")};
            float ShortcutY=Y+(P->Equipped?70:42);
            Rect(C/S-287,ShortcutY,267,257,Ink);
            for(int I=0;I<8;I++)Label(Shortcuts[I],C/S-273,ShortcutY+21+I*30,.85f,Paper);
            const TCHAR* Lines[]={TEXT("WASD / Arrows     Shift to sprint"),TEXT("Space    Jump or swim"),TEXT("Left / Right    Break / Place"),TEXT("Middle    Pick block"),TEXT("1-9 or wheel    Change block"),P->SiegeId>=0?TEXT("F   Field aid    /    8 blocks"):TEXT("F    Fly      Space / Ctrl    Up / Down"),P->Survival?TEXT("V    Camera      T    Pet mode"):P->Partner>=0?TEXT("V   Camera   Shift+T   Sunlight"):TEXT("V    Camera      T    Sunlight"),TEXT("Home    Start        M    Music")};
            for(int I=0;I<8;I++)Label(Lines[I],X+13,Y+63+I*30,.85f,Paper);
            Label(P->Partner>=0?TEXT("T    Cycle pet mode"):TEXT("B    Invite a wild visitor"),X+13,Y+303,.85f,MintColor);
            Label(FString::Printf(TEXT("X %.0f    Y %.0f    Z %.0f"),D.Feet.X,D.Feet.Y,D.Feet.Z),X+13,Y+333,.85f,Dim);
        }
        bool FortAim=P->SiegeId>=0 && !P->Help && P->Aiming && !P->Blocking && P->Equipped &&
            (P->Gear==Bow || P->Gear==Volley) && P->FortPieces.Contains(P->Target);
        if(FortAim){
            Chip(-78,263,156,29,Ink);
            Type(TEXT("Fort in the way"),0,277,16,Bold,Amber,true);
        }else if(!P->Help && P->Aiming && !P->Blocking && !P->Drawing)
        {
            int B=P->At(P->Target);
            int Loss=D.Fracture.FindRef(Index(P->Target.X,P->Target.Y,P->Target.Z));
            bool Hard=P->ToolTier(P->ToolId())<Hardness(B);
            if(Loss || (Hard && P->Equipped))
            {
                Rect(-106,266,212,41,Ink);
                Label(FString::Printf(TEXT("%s   /   %s"),Name(B),TierName(Hardness(B))),0,280,.87f,Hard?Amber:Paper,true);
                Rect(-94,294,188,6,TileBg);
                Rect(-94,294,188.f*Loss/Strength(B),6,Amber);
            }
        }
        if(P->Blocking && P->Raise>.65f)Label(P->HeavyGrip()?TEXT("BRACE   35%"):TEXT("GUARD"),0,271,.8f,MintColor,true);
        FString Msg=P->MessageTime>0?P->Notice:FString(P->Equipped?GearName(P->Gear):Name(P->HeldBlock()));
        if(P->HeavyGrip() && P->MessageTime<=0)Msg+=P->PadActive?TEXT("   /   2H    ZL  Brace"):TEXT("   /   2H    R  Brace");
        if(P->CubeMode){
            Msg=P->CubeMode==2?TEXT("Aim at open ground"):TEXT("Aim at a wild animal");
            Msg+=P->PadActive?TEXT("     ZR  Throw     ZL  Cancel"):TEXT("     Left-click  Throw     Right-click  Cancel");
        }
        float W=Type(Msg,0,0,20,Semi,Paper,false,0,true);
        float NameY=BarY-((P->TrayTime>0 || P->Help)?76:34);
        Chip(-W*.5f-15,NameY-19,W+30,39,Ink);
        Type(Msg,0,NameY,20,Semi,Paper,true);
        if(!P->Help)for(int I=0;I<2;I++)
        {
            float A=(I?1:2.1f)*S;
            auto Color=I?(FortAim?Amber:Paper):Ink;
            DrawRect(Color,C-A,M-9*S,2*A,18*S);
            DrawRect(Color,C-9*S,M-A,18*S,2*A);
        }
        if(D.Feet.Z<14 && P->ActiveVault<0)Label(FString::Printf(TEXT("Depth  %d     Copper  %d     Ruby  %d"),FMath::FloorToInt32(D.Feet.Z),D.Metal,D.Gems),0,BarY-119,.91f,Amber,true);
        if(D.Flying && P->ActiveVault<0) Label(TEXT("FLIGHT"),0,BarY-97,.85f,Amber,true);
    }
    if(P->Equipped && !P->Menu)
    {
        for(int I=0;I<GearCount;I++)
        {
            Slot(Count+I,I,BarY,P->Gear==I,true);
            if(!P->Locked(I))
            {
                float Ratio=!P->Survival?1.f:FMath::Clamp(1.f-float(D.Wear.FindRef(I))/P->Capacity(I),0.f,1.f);
                FLinearColor Fill=Ratio>.5f?MintColor:Ratio>.2f?Amber:FLinearColor(1,.19f,.11f);
                float Left=-286+64*I;
                Rect(Left,BarY+68,60,11,Ink);
                Rect(Left+2,BarY+70,56,7,Ratio>0?TileBg:FLinearColor(.5f,.04f,.02f));
                Rect(Left+2,BarY+70,56*Ratio,7,Fill);
            }
            if(P->Locked(I)){Rect(-286+64*I,BarY+2,60,60,FLinearColor(0,0,0,.7f));Label(TEXT("Craft"),-256+64*I,BarY+29,.8f,Amber,true);}
        }
    }
    else if(!P->Menu && P->Tray()==1){
        for(int I=0;I<10;I++){
            int X=-286+I*57;
            bool On=D.MachineSlot==I;
            float Top=BarY-(On?6:0);
            Chip(X,Top,55,64,On?Butter:TileBg);
            Icon(Device(I),X+8,Top+13,40);
            Type(FString::FromInt((I+1)%10),X+5,Top+10,14,Bold,On?Ink:Paper);
        }
    }
    else for(int I=0;I<9;I++)Slot(D.Bar[I],I,BarY,I==D.Slot||P->Hover==40+I,true);
    if(!P->Menu && !P->Help && !P->Monitor && !P->FallenScout() && !P->HostPaused){
        float Left=-C/S+32, Row=-L.Top/S+(P->SiegeId>=0?304:83);
        for(int K=0;K<2;K++){
            const auto& Cue=P->Tracks[K];
            if(Cue.Id<0 || Cue.Range>(K?18:26))continue;
            const FLinearColor Hue=Cue.Alerted?FLinearColor(1,.25f,.1f):Cue.Hostile?Amber:MintColor;
            const float HeightPx=K?38:57;
            Chip(Left,Row,244,HeightPx,Ink);
            Rect(Left,Row,3+6*Cue.Pulse,HeightPx,Hue);
            // A block arrow rotates with the camera. Up means straight ahead.
            float R=FMath::DegreesToRadians(Cue.Angle);
            FVector2D Along(FMath::Sin(R),-FMath::Cos(R)),Side(-Along.Y,Along.X);
            FVector2D Tip=FVector2D(Left+25,Row+HeightPx*.5)+Along*(9.+4*Cue.Pulse);
            auto Pixel=[&](FVector2D At){Rect(At.X-2,At.Y-2,4,4,Hue);};
            for(int N=0;N<7;N++)Pixel(Tip-Along*(3.*N));
            for(int Sign:{-1,1})for(int N=1;N<=2;N++)Pixel(Tip+(Side*double(Sign)-Along)*(3.*N));
            FString Title=K?FString::Printf(TEXT("Scout %d"),Cue.Id+1):FString(P->TownName(Cue.Id));
            Type(Title,Left+48,Row+18,18,Bold,Paper);
            Type(FString::Printf(TEXT("%d blk"),FMath::CeilToInt(Cue.Range)),Left+181,Row+18,15,Semi,Hue);
            if(!K){
                FString State=Cue.Crown?TEXT("Relic guard"):TEXT("Hunters");
                State+=Cue.Alerted?TEXT("  /  Alerted"):Cue.Hostile?TEXT("  /  Unaware"):TEXT("  /  Peaceful");
                Type(State,Left+48,Row+39,15,Semi,Hue);
            }
            Row+=HeightPx+7;
        }
    }
    if(!P->Menu && P->Celebration>0 && P->Partner>=0){
        // Keep the halo, crosshair and enemy health clear. A relic occupies the center.
        float Age=3.5f-P->Celebration;
        float Ease=FMath::SmoothStep(0.f,.24f,Age)*FMath::SmoothStep(0.f,.28f,P->Celebration);
        float Mid=0,Top=-L.Top/S+(P->Survival?119:48)-24*(1-Ease);
        if(P->Proclamation>0){Mid=-C/S+176;Top=-L.Top/S+104;}
        float Width=Type(P->Congratulations,0,0,26,Black,Paper,false,-.45f,true);
        float FontSize=26*FMath::Min(1.f,(P->Proclamation>0?245.f:405.f)/FMath::Max(1.f,Width));
        float Half=FMath::Max(142.f,Width*FontSize/52+43);
        FLinearColor Gold(1,.72f,.18f,Ease);
        Chip(Mid-Half,Top,Half*2,76,FLinearColor(.004f,.026f,.021f,.96f*Ease));
        Rect(Mid-Half+6,Top,2*Half-12,3,Gold);
        Type(FString::Printf(TEXT("LEVEL  %d"),P->Rank(P->Partner)),Mid,Top+20,16,Black,Gold,true,1.7f);
        Type(P->Congratulations,Mid,Top+48,FontSize,Black,FLinearColor(1,.91f,.68f,Ease),true,-.45f);
        for(int Side:{-1,1}){
            float X=Mid+Side*(Half-23),Y=Top+39;
            float R=8+2*FMath::Sin(8*Age);
            Rect(X-2,Y-R,4,2*R,Gold);Rect(X-R,Y-2,2*R,4,Gold);
            Rect(X-4,Y-4,8,8,Gold);
        }
    }
    if(!P->Menu && P->Proclamation>0 && D.Discoveries.IsValidIndex(D.StormIndex)){
        const auto E=D.Discoveries[D.StormIndex];
        const auto Tint=P->StormColor(E.Z);
        const float Fade=FMath::Clamp(FMath::Min((8-P->Proclamation)*3,P->Proclamation*2),0.f,1.f);
        const float Top=28-20*(1-Fade);
        const FLinearColor Jewel=FLinearColor::FromSRGBColor(
            E.X==0?FColor(255,101,21):E.X==1?FColor(65,200,255):E.X==2?FColor(87,255,162):FColor(201,141,255));
        float Age=8-P->Proclamation;
        FRandomStream Sparks(E.Z);
        for(int J=0;J<56;J++){
            float Life=FMath::Fmod(Age*.39f+Sparks.FRand(),1.f);
            float X=(J%2?1:-1)*(334+Life*Sparks.FRandRange(70,300));
            float Y=Top+66+Life*Sparks.FRandRange(-143,143);
            float SparkSize=Sparks.FRandRange(2,7);
            Rect(X,Y,SparkSize,SparkSize,FLinearColor(Jewel.R,Jewel.G,Jewel.B,Fade*(1-Life)));
        }
        const FLinearColor GoldLight(1,.77f,.3f,Fade),Ivory(1,.96f,.84f,Fade);
        Rect(-358,Top+7,716,124,FLinearColor(.006f,.025f,.034f,.93f*Fade));
        Rect(-348,Top,696,138,FLinearColor(.006f,.025f,.034f,.82f*Fade));
        for(int Side:{-1,1}){
            const float GemX=Side*314;
            for(int J=-5;J<=5;J++){
                float W=7*(6-FMath::Abs(J));
                Rect(GemX-W,Top+65+J*7,2*W,7,GoldLight);
                if(W>9){
                    Rect(GemX-W+8,Top+65+J*7,2*W-16,7,FLinearColor(Jewel.R,Jewel.G,Jewel.B,Fade));
                    Rect(GemX,Top+65+J*7,W-8,7,FLinearColor(.02f,.04f,.10f,Fade*.47f));
                }
            }
            Rect(GemX-12,Top+55,8,8,Ivory);
            for(int J=0;J<6;J++)Rect(Side*(361+J*11)-4,Top+34+J*6,8,69-12*J,FLinearColor(Tint.R,Tint.G,Tint.B,Fade*(1-.14f*J)));
            Rect(Side*240-100,Top+20,200,2,GoldLight);
            Rect(Side*255-85,Top+118,170,2,GoldLight);
        }
        Label(P->StormName(E.Z).ToUpper(),0,Top+21,1.03f,GoldLight,true);
        Label(FString(P->RelicName(E.X)).ToUpper(),0,Top+60,2.62f,Ivory,true);
        Label(E.Y<0?FString(TEXT("You claimed the relic    /    +25% attack    +6% armor")):
            FString::Printf(TEXT("%s claimed the relic    /    Its hunters now wear crowns"),P->TownName(E.Y)),0,Top+96,1.f,Ivory,true);
        Label(P->PadActive?TEXT("New ore veins surfaced"):TEXT("New ore veins surfaced    /    K   Villages & relics"),0,Top+119,.88f,GoldLight,true);
    }
}
