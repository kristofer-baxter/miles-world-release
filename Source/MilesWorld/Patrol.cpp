#include "Vale.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void AValeHUD::PatrolMap(AValePawn* P)
{
    const auto& D=*P->Data;
    if(D.Towns.Num()!=4)return;
    Vale::Layout L(Canvas->SizeX,Canvas->SizeY);
    float S=L.S,C=L.CX,T=L.Top;
    FLinearColor Back(.006f,.018f,.029f,.96f),Panel(.021f,.056f,.078f),Paper(.9f,.95f,1),Soft(.5f,.72f,.79f),Gold(1,.68f,.14f);
    FLinearColor Hue[]={FLinearColor(1,.27f,.1f),FLinearColor(.23f,.68f,1),FLinearColor(.4f,.95f,.42f),FLinearColor(.8f,.47f,1)};
    auto Box=[&](float X,float Y,float W,float H,FLinearColor K){DrawRect(K,C+S*X,T+S*Y,S*W,S*H);};
    auto Say=[&](FString Msg,float X,float Y,float Size,FLinearColor K){DrawText(Msg,K,C+S*X,T+S*Y,GEngine->GetLargeFont(),Size*S);};
    int Watch=P->WatchTown;
    FVector OriginPoint=Watch<0?FVector(64,64,0):FVector(D.Towns[Watch]);
    double Range=Watch<0?640:40;
    auto XY=[&](FVector V){return FVector2D(-320+235*(V.X-OriginPoint.X)/Range,240+235*(V.Y-OriginPoint.Y)/Range);};
    auto Inside=[](FVector2D A){return A.X>=-555 && A.X<=-85 && A.Y>=5 && A.Y<=475;};
    auto Dot=[&](FVector V,int R,FLinearColor K){auto A=XY(V);if(Inside(A))Box(A.X-R,A.Y-R,2*R,2*R,K);};
    auto Line=[&](FVector A,FVector B,FLinearColor K,float Width){
        auto U=XY(A),V=XY(B);
        if(!Inside(U))return;
        auto Diff=V-U;
        double Frac=1;
        if(Diff.X!=0)Frac=FMath::Min(Frac,((Diff.X>0?-85:-555)-U.X)/Diff.X);
        if(Diff.Y!=0)Frac=FMath::Min(Frac,((Diff.Y>0?475:5)-U.Y)/Diff.Y);
        V=U+Diff*Frac;
        DrawLine(C+U.X*S,T+U.Y*S,C+V.X*S,T+V.Y*S,K,S*Width);
    };
    Box(-590,-58,1180,608,Back);
    Say(TEXT("Village inspector    /    LIVE"),-558,-40,1.2f,Gold);
    Say(Watch<0?TEXT("Region    /    North up"):P->TownName(Watch),-256,-37,.94f,Paper);
    Box(-555,5,470,470,Panel);
    for(int J=1;J<10;J++){
        Box(-555+47*J,5,1,470,Back);Box(-555,5+47*J,470,1,Back);
    }
    int Ready=0;
    for(int I=0;I<4;I++){
        if(P->Eligible(I))Ready++;
        FVector O(D.Towns[I]);
        if(Watch==I){
            for(int J=0;J<D.Built[I];J++){
                auto& E=P->PlansByTown[I][J];
                if(P->At(E.Key)==E.Value)Dot(FVector(E.Key),3,FLinearColor(.15f,.24f,.26f));
            }
            for(int J=0;J<2;J++)if(P->Residents[2*I+J].Active)Dot(P->Residents[2*I+J].Feet,3,Gold);
        }
        if(P->RouteType[I]){
            Line(O,P->PatrolEnd[I],Hue[I],1.5f);Dot(P->PatrolEnd[I],4,Hue[I]);Dot(P->PatrolSite[I],4,Paper);
        }
        Dot(O,6,Hue[I]);
        if(Watch<0){auto UV=XY(O);Say(P->TownName(I),UV.X-32,UV.Y+8,.72f,Hue[I]);}
        for(int J=53+I*8;J<61+I*8 && J<P->Herd.Num();J++){
            auto& A=P->Herd[J];if(A.Pos.Z<0)continue;
            Line(A.Pos,A.Goal,Hue[I],1);Dot(A.Pos,3,A.Variant==200?Paper:Hue[I]);
        }
        float Y=78+I*103;
        Box(-48,Y,598,96,Panel);Box(-48,Y,4,96,Hue[I]);
        FString Status=(D.Treaties&(1<<I))?TEXT("Treaty"):!P->Living[I]?TEXT("Ruins"):D.Stages[I]==0?TEXT("Building"):TEXT("Eligible");
        Say(FString::Printf(TEXT("%s    /    %s     %d people     %d power"),P->TownName(I),*Status,P->Living[I]?D.Population[I]:0,P->Might(I)),-30,Y+6,.97f,Hue[I]);
        Say(FString::Printf(TEXT("%s + %s     %d %s     Stock %d/6"),P->Present(I*2+1)?P->Career(I*2+1):TEXT("Vacant"),P->Present(I*2)?P->Career(I*2):TEXT("Vacant"),D.Inputs[I],P->Harvest(I),D.Supplies[I]),-30,Y+31,.88f,Paper);
        auto Site=P->PatrolSite[I];
        Say(P->RouteType[I]?FString::Printf(TEXT("%s    %s    (%d, %d)   %d tamed    Gear %d/6"),P->RouteType[I]==3?TEXT("Relic guard"):P->RouteType[I]==2?TEXT("Relic patrol"):TEXT("Hunt"),D.Trek[I]<(P->RouteType[I]==2?65:27.5)?TEXT("Outbound"):TEXT("Returning"),int(Site.X),int(Site.Y),D.Tamed[I],P->PatrolTier(I)):FString(TEXT("At home    /    First hall and four people needed")),-30,Y+55,.83f,Soft);
        Box(-30,Y+83,554,4,Back);Box(-30,Y+83,554*D.ShiftTime[I]/18.f,4,Hue[I]);
    }
    Dot(D.Feet,5,Gold);
    int Due=FMath::CeilToInt(FMath::Max(0.f,P->FirstRaid+D.Round*P->RaidSpacing-D.Season));
    int Next=D.Round%4;
    Say(FString::Printf(TEXT("War clock    %02d:%02d    /    %d of 4 eligible"),int(D.Season)/60,int(D.Season)%60,Ready),-46,-39,1.2f,Gold);
    Say(!P->Survival?TEXT("Explore    /    Attacks disabled"):Ready<2?TEXT("No eligible pair"):P->RaidTarget>=0?FString::Printf(TEXT("Incoming    /    %s"),P->TownName(P->RaidTarget)):TEXT("Survive    /    Raids enabled"),-46,-2,.94f,Paper);
    Say(FString::Printf(TEXT("Next check    %02d:%02d     /     %s%s"),Due/60,Due%60,P->TownName(Next),P->Eligible(Next)?TEXT(""):TEXT("   (skip)")),-46,30,.96f,Soft);
    if(P->RaidTarget>=0)Line(FVector(D.Towns[(D.Round-1)%4]),P->RaidTo,Gold,3);
    Say(TEXT("White   patrol     /     Gold   player & workers     /     Lines   routes"),-554,493,.82f,Soft);
    Say(TEXT("PgUp / PgDn   zoom to town       Ctrl + F7   close"),-46,497,.92f,Paper);
}