#include "Vale.h"

namespace Vale
{
int Hardness(int B)
{
    switch(B)
    {
    case Meadow:case Needles:case Honey:case Snow:case Water:case Sand:case Loam:case Clay:case Practice:return 0;
    case Granite:case Slate:case Moss:case Brick:case Marble:case Copper:case Gold:return 2;
    case Ruby:return 3;
    case Coal:return 4;
    default:return 1;
    }
}
int Strength(int B)
{
    switch(B)
    {
    case Loam:case Clay:return 18;
    case Cedar:case Birch:return 36;
    case Granite:case Moss:case Brick:return 48;
    case Slate:case Marble:case Copper:case Gold:return 60;
    case Ruby:return 96;
    case Coal:return 168;
    default:return Hardness(B)?24:10;
    }
}
const TCHAR* TierName(int Tier)
{
    static const TCHAR* Names[]={TEXT("Soft"),TEXT("Wood"),TEXT("Stone"),TEXT("Copper"),TEXT("Ruby"),TEXT("Star")};
    return Names[FMath::Clamp(Tier,0,5)];
}
}

int AValePawn::ToolId() const
{
    return Equipped?Gear:int(Vale::GearCount)+HeldBlock();
}

int AValePawn::ToolTier(int Id) const
{
    using namespace Vale;
    if(Id>=GearCount)return FMath::Clamp(Hardness(Id-GearCount),1,2);
    if(Id==Pick)return Survival?Data->PickTier:5;
    if(Id==Hammer || Id==Staff)return 3;
    if(Id==Blade && Own(Forge))return 4;
    if(Id==Blade || Id==Axe || Id==Lance || Id==Volley)return 2;
    return 1;
}

int AValePawn::Capacity(int Id) const
{
    using namespace Vale;
    if(Id>=GearCount)return Strength(Id-GearCount);
    return 80+ToolTier(Id)*56;
}

bool AValePawn::Spend(int Id,int Amount)
{
    if(Id<0)return false;
    if(!Survival && Id<Vale::GearCount)return true;
    int& Used=Data->Wear.FindOrAdd(Id);
    int Max=Capacity(Id);
    if(Used>=Max)
    {
        Tell(TEXT("Worn out   /   J to repair"),1);
        return false;
    }
    Used=FMath::Min(Max,Used+Amount);
    if(Used==Max && Id>=Vale::GearCount)
    {
        Used=0;
        Tell(TEXT("Fresh block from the library"),.7f);
    }
    Dirty=true;
    return true;
}

bool AValePawn::Mine(FIntVector P,int Id,bool Secondary)
{
    using namespace Vale;
    int B=At(P);
    if(B>=Shaft && B<=Reliquary){Tell(TEXT("Fixed structure"));return false;}
    if(!B || Id<0 || P.Z<=Bottom || InFlight(P))return false;
    if(B==Chest && Data->Stash.Contains(Index(P.X,P.Y,P.Z))){Tell(TEXT("Empty chest first   /   Shift + X"));return false;}
    int Tier=ToolTier(Id),Need=Hardness(B);
    int Advantage=Tier-Need;
    // One swing costs wear once, even for the axe, pick and shovel areas.
    if(!Secondary && !Spend(Id,Advantage>0?1:2))return false;
    if(!Secondary)ContactAudio(Id,B);
    if(Advantage<0)
    {
        if(!Secondary)
        {
            Tell(FString::Printf(TEXT("Needs %s or better   /   U upgrades pick"),TierName(Need)),1);
        }
        return false;
    }
    bool Ideal=(Id==Pick && Need>=2) || (Id==Axe && (B==Cedar||B==Birch||B==Boards)) || (Id==Spade && Need==0);
    int Damage=Advantage==0?12:Advantage==1?24:48;
    if(Ideal && Advantage>0)Damage*=2;
    if(Id==Hammer)Damage*=2;
    int Key=Index(P.X,P.Y,P.Z);
    int& Loss=Data->Fracture.FindOrAdd(Key);
    Loss+=Damage;
    Dirty=true;
    if(!Secondary)Swing=.18f;
    if(Loss<Strength(B))
    {
        if(!Secondary)Burst(P,B,true);
        return false;
    }
    if(B==Bed || B==BedEnd){
        auto Other=P+FIntVector(B==Bed?1:-1,0,0);
        if(At(Other)==(B==Bed?BedEnd:Bed)){Change(Other,Air);QueueDrop(Other);}
        if(Data->Rest==P || Data->Rest==Other)Data->Rest=FIntVector(0,0,-999);
    }
    Harvest(P,B);
    if(!Secondary && B!=Water)CompleteStep(1);
    Change(P,Air);
    if(B!=Water)QueueDrop(P);
    return true;
}

void AValePawn::Service(bool Upgrade)
{
    using namespace Vale;
    if(!Survival){Tell(TEXT("Explore gear is fully upgraded and never wears out"));return;}
    int Id=Upgrade?int(Pick):ToolId();
    if(!Upgrade)
    {
        if(Id>=GearCount || !Data->Wear.FindRef(Id)){Tell(TEXT("No repair needed"));return;}
        if(Data->Wood>0)Data->Wood--;
        else if(Data->Stone>0)Data->Stone--;
        else {Tell(TEXT("Repair needs 1 wood or stone   /   Q to gather by hand"));return;}
    }
    else
    {
        if(Data->PickTier>=5){Tell(TEXT("Star pick   /   Maximum tier"));return;}
        int CopperCost=Data->PickTier==2?3:0;
        int Rubies=Data->PickTier==3?3:Data->PickTier==4?6:0;
        int Wild=Data->PickTier==4?4:0;
        if(Data->Metal<CopperCost || Data->Gems<Rubies || Data->Shards<Wild)
        {
            Tell(CopperCost?TEXT("Copper pick   /   Mine 3 copper below 0"):Wild?TEXT("Star pick   /   6 rubies and 4 wild shards"):TEXT("Ruby pick   /   Mine 3 rubies below -28"),3);
            return;
        }
        Data->Metal-=CopperCost; Data->Gems-=Rubies;Data->Shards-=Wild;
        Data->PickTier++;HandId=-1;
    }
    Data->Wear.Remove(Id);
    Tell(Upgrade?FString::Printf(TEXT("%s pick   /   Upgraded"),TierName(Data->PickTier)):FString(TEXT("Repaired")));
    Dirty=true;Sound(true,Gold);
}
