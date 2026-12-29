#include "Vale.h"

void Vale::Mesh::Furniture(FVector Base,int Kind)
{
    FColor Oak(102,42,16,19),Trim(177,86,25,19),Red(202,15,35,24),GoldTrim(252,151,14,50);
    auto Part=[&](double X,double Y,double Z,double A,double B,double C,FColor Color){
        Box(Base+FVector(X,Y,Z),FVector(A,B,C),Color);
    };
    if(Kind==Chest)
    {
        Part(0,0,33,42,42,29,Oak);Part(0,0,74,44,44,10,Trim);
        for(int D:{-1,1}){
            Part(0,30*D,45,45,4,42,Oak);
            Part(44*D,0,61,3,8,10,GoldTrim);
        }
    }
    else if(Kind==Shelf)
    {
        for(int D:{-1,1})Part(0,D*45,50,24,5,50,Oak);
        for(int I=0;I<4;I++)Part(0,0,5+30*I,25,40,4,Trim);
        for(int I=0;I<3;I++)for(int J=0;J<7;J++)
            Part(0,-33+11*J,18+30*I,19,5,7+(I+J)%3,(I+J)%3==0?Red:J%2?GoldTrim:FColor(12,111,96,18));
    }
    else
    {
        bool Bedding=Kind==Bed || Kind==BedEnd;
        int Span=Kind==Chair?24:39,Top=Bedding?28:Kind==Chair?46:82;
        for(int A:{-1,1})for(int B:{-1,1})Part(A*Span,B*Span,Top*.5,6,6,Top*.5,Oak);
        Part(0,0,Top,Span+9,Span+9,6,Trim);
        if(Bedding){
            Part(0,0,42,50,47,9,Red);
            Part(0,0,30,50,48,4,Trim);
            if(Kind==Bed){
                Part(-22,0,57,21,38,7,FColor(255,235,206,22));
                Part(-46,0,38,4,48,37,Oak);
                Part(-46,0,76,4,49,3,GoldTrim);
            }else{
                Part(27,0,52,6,47,2,GoldTrim);
                Part(46,0,35,4,48,23,Oak);
            }
        }
        if(Kind==Chair){Part(-28,0,71,5,32,26,Oak);Part(0,0,55,23,30,4,Red);}
    }
}

void AValePawn::Furnish(bool Withdraw)
{
    using namespace Vale;
    if(InFlight(Target))return;
    if(At(Target)==BedEnd)Target.X--;
    if(At(Target)==Bed)
    {
        if(SiegeId>=0){Tell(TEXT("No sleeping during a challenge"));return;}
        if(Survival && Night())for(auto& C:Herd)
            if(C.Pos.Z>=0 && (C.Kind>=10 || C.Alert>0) && FVector::Dist(C.Pos,Data->Feet)<12){
                Tell(TEXT("Enemies nearby   /   Clear the area to rest"));return;
            }
        Data->Rest=Target;
        if(Night()){
            Data->Hour=7;SunTimer=0;Health=100;Grace=4;
            Tell(TEXT("Good morning   /   Return point saved"));
        }else Tell(TEXT("Return point saved   /   Sleep after 19:00"));
    }
    else
    {
        int Key=Index(Target.X,Target.Y,Target.Z);
        auto Stock=Data->Stash.FindRef(Key);
        if(Withdraw){
            Data->Wood+=Stock.X;Data->Stone+=Stock.Y;Data->Fiber+=Stock.Z;Data->Stash.Remove(Key);
            Tell(TEXT("Supplies collected"));
        }else{
            Stock+=FIntVector(Data->Wood,Data->Stone,Data->Fiber);
            if(Stock!=FIntVector::ZeroValue)Data->Stash.Add(Key,Stock);
            Data->Wood=Data->Stone=Data->Fiber=0;
            Tell(FString::Printf(TEXT("Stored   /   %d wood   %d stone   %d fiber"),Stock.X,Stock.Y,Stock.Z));
        }
    }
    Dirty=true;
}
