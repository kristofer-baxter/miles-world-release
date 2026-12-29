#include "PatrolGear.h"

void AValePawn::Homeward()
{
    Data->Feet=Home;
    if(Vale::In(Data->Rest) && At(Data->Rest)==Vale::Bed)
    {
        FVector Here=FVector(Data->Rest)+FVector(.5,.5,1.001);
        if(!Overlap(Here))Data->Feet=Here;
    }
    while(Overlap(Data->Feet) && Data->Feet.Z<Vale::Height)Data->Feet.Z++;
    Data->Look=FRotator(-12,-6,0);
    Speed=FVector::ZeroVector;
    Dirty=true;
}

void AValePawn::SwitchMode()
{
    if(!Survival && SiegeId<0 && (Equipped || Data->PackedKit)){
        Data->PackedKit=true;
        Data->Made|=(1<<Vale::Plans)-1;
        Data->PickTier=5;
    }
    Survival=!Survival;
    Dirty=true;
    Blocking=Pending=false; Raise=0;
    HandId=-1;
    Character();
    Arrows.Reset();
    Drawing=false;
    Charge=Flash=TargetTime=Recovery=0;
    Threat=LastHit=-1;
    Health=100;
    Grace=Survival?4:0;
    for(auto& C:Herd)
    {
        C.Notice=C.Alert=C.Windup=C.Bite=C.Panic=0;
        C.Health=C.MaxHealth();
        C.Goal=C.Pos;
    }
    if(Survival)
    {
        if(!Data->PackedKit){
            Equipped=true;
            Gear=Own(Vale::SwordPlan)?Vale::Blade:Own(Vale::SpearPlan)?Vale::Lance:Own(Vale::BowPlan)?Vale::Bow:Vale::Axe;
        }
        NextGuest=7;
        Tell(Data->PackedKit?TEXT("Survive   /   Gear kept    /    Durability active"):TEXT("Survive   /   Gather logs, stone and leaves    /    C to craft"),3);
    }
    else Tell(TEXT("Explore   /   Peaceful wildlife"));
}

void AValePawn::FightTick(float Dt)
{
    Threat=-1;
    TargetTime-=Dt;
    if(!Survival)return;
    Grace-=Dt; Flash-=Dt; Recovery-=Dt;
    if(Recovery<=0)Health=FMath::Min(100.f,Health+Dt*3);
}

bool AValePawn::Hunt(int Id,float Dt)
{
    auto& C=Herd[Id];
    if((SiegeId>=0 && (!WaveNo || Id<38 || Id>43)) || CaughtUntil.FindRef(Id)>MachineClock){C.Windup=0;return false;}
    if(ActiveVault>=0 && (Id<45 || Id>=53)){C.Windup=C.Alert=0;return false;}
    C.Alert-=Dt;
    C.Bite-=Dt;
    const bool Rex=C.Kind==7;
    const bool Hunter=C.Kind>=10 || Rex || (C.Kind==0 && Id%3==0);
    int Visitor=0;
    FVector Victim=ClosestScout(C.Pos,&Visitor);
    const double Distance=FVector::Dist(C.Pos,Victim);
    const bool Patrol=C.Scout();
    const Vale::PatrolGear Kit(C,Id);
    const double Detection=Patrol?C.SightRange(Victim-C.Pos):(C.Crowned?36:Rex || C.Kind>=10?29:13);
    if((!Visitor && Grace>1) || Distance>(C.Crowned?40:32) || (C.Alert<=0 && (!Hunter || Distance>Detection)))
    {
        C.Notice=C.Windup=0;
        return false;
    }
    // Check the nearest body part against solid terrain, including player-built walls.
    FVector Center=Victim+FVector(0,0,1);
    FVector Near=C.Bounds.Max,Impact;
    for(const auto& Part:C.Hull)
    {
        FVector Point=Part.GetClosestPointTo(Center);
        if(FVector::DistSquared(Point,Center)<FVector::DistSquared(Near,Center))Near=Point;
    }
    double Gap=FVector::Dist(Near,Center);
    bool Visible=!Strike(Center,Near,0,Impact,0,true);
    // Patrols need a sustained look to start a chase. A direct hit already sets Alert.
    if(Patrol && C.Alert<=0){
        C.Notice=Visible?C.Notice+Dt:0;
        if(C.Notice<(C.Crowned?.55f:.9f)){C.Windup=0;return false;}
    }
    C.Notice=0;
    if(Hunter && Visible)C.Alert=5;
    if(C.Alert<=0){C.Windup=0;return false;}
    if(!Visitor && (Threat<0 || (C.Windup>0 && Herd[Threat].Windup<=0)
        || ((C.Windup>0)==(Herd[Threat].Windup>0) && Distance<FVector::Dist(Herd[Threat].Pos,Victim))))Threat=Id;
    const bool Bomb=C.Kind==12;
    double Reach=Patrol?Kit.Reach:C.Crowned?2.1:C.Kind==18?3.6:Bomb?3.8:C.Kind==13?8.:C.Kind==17?5.:Rex||C.Kind==11?2.2:1.42;
    if(!Visible || Gap>Reach || C.Bite>0 || (!Visitor && Grace>0))
    {
        C.Windup=0;
        return true;
    }
    if(C.Windup<=0)
    {
        if(Patrol)C.BeginBlow(Id);
        C.Windup=Patrol?Kit.Draw:C.Kind==18?.94f:Bomb?1.45f:C.Kind==13?.95f:C.Kind==16?1.05f:C.Kind==14?.32f:Rex?.57f:.47f;
        if(Bomb){Tell(TEXT("Cinder pod!   Run away or raise a shield"),1.4f);Sound(true,Vale::Ruby);}
        C.CallIn=CallDelay=0;
        return true;
    }
    if(Patrol && !Visitor && Kit.Weapon!=Vale::Bow){
        float Lead=Kit.Weapon==Vale::Hammer?.23f:.11f;
        if(C.Windup>Lead && C.Windup-Dt<=Lead)SwingAudio(Kit.Weapon,.64f);
    }
    if(Patrol && Kit.Weapon==Vale::Lance && C.Windup<=.19f)
        Lunge(Id,Victim-C.Pos,FMath::Min(double(Dt)*4.,Distance-1.15));
    C.Windup-=Dt;
    if(C.Windup>0)return true;
    C.Bite=Patrol?Kit.Recovery:C.Crowned?.84f:C.Kind==18?1.75f:C.Kind==13||C.Kind==17?3.6f:1.05f;
    int Damage=C.Kind==11?41:C.Kind==10?19:Rex?36:C.Kind==0?14:23;
    if(C.Kind>=10){
        constexpr int Blows[]={19,41,48,12,11,20,35,13,39,18,18,18,18};
        Damage=Blows[C.Kind-10]+(C.Fury>0?6:0);
        if(Patrol){
            Damage=Kit.Damage;C.LandBlow(Kit.Recovery);
            if(!Visitor && Kit.Weapon==Vale::Bow)SwingAudio(Kit.Weapon,.65f);
        }
    }
    if(SiegeId>=0)Damage=Damage*(100+10*SiegeBoost())/100;
    FVector Facing=FRotator(0,Data->Look.Yaw,0).Vector();
    bool Guarded=Blocking && CanGuard() && Raise>.65f && FVector::DotProduct(Facing,(C.Pos-Data->Feet).GetSafeNormal2D())>.42;
    FVector SourcePoint=C.Pos;
    if(Bomb){
        FIntVector Core(FMath::FloorToInt32(C.Pos.X),FMath::FloorToInt32(C.Pos.Y),int(C.Pos.Z));
        for(FIntVector D:{FIntVector(0,0,1),FIntVector(1,0,0),FIntVector(-1,0,0),FIntVector(0,1,0),FIntVector(0,-1,0)})
            Burst(Core+D,D.Z?Vale::Gold:Vale::Ruby,false);
        Sound(false,Vale::Coal);Stow(Id);C.Wait=24;Threat=-1;
        if(LastHit==Id)TargetTime=0;
    }
    if(!Visitor && WallBlocks(SourcePoint,Victim)){Effect(Sfx::Hurt);return true;}
    if(Visitor){HitScout(Visitor,Damage,SourcePoint);return true;}
    if(Patrol)ContactAudio(Kit.Weapon,Guarded || Protection()>0?Vale::Copper:Vale::Air,.68f);
    if(Guarded && HeavyGrip()){
        Damage=FMath::RoundToInt(Damage*.65f);
        Recoil=1;Effect(Sfx::Guard);Tell(TEXT("Braced   /   35% blocked"),.65f);
    }else if(Guarded)
    {
        Recoil=1; Grace=.4f;
        if(Own(Vale::Bulwark)){C.Bite+=1.4f;Grace=.95f;}
        Effect(Sfx::Guard);
        Tell(Own(Vale::Bulwark)?TEXT("Guard break   /   Stunned!"):TEXT("Blocked!"),.7f);
        return true;
    }
    Damage=FMath::RoundToInt(Damage*(100-Protection())*.01f);
    if(C.Kind==13){Chill=2.4f;Burst(FIntVector(int(C.Pos.X),int(C.Pos.Y),int(C.Pos.Z)+1),Vale::Frost,false);}
    if(C.Kind==15)C.Health=FMath::Min(C.MaxHealth(),C.Health+Damage);
    if(C.Kind==17)for(auto& Ally:Herd)
        if(Ally.Kind>=10 && Ally.Pos.Z>=0 && FVector::Dist(Ally.Pos,C.Pos)<12)Ally.Fury=5;
    Health=FMath::Max(0.f,Health-Damage);
    Recovery=8; Grace=.62f; Flash=.34f;
    Effect(Sfx::Hurt);
    Tell(FString::Printf(TEXT("%s hit you   /   -%d HP"),Family(C.Kind),Damage),1);
    if(Health<=0)
    {
        if(SiegeId>=0){FallInSiege();return false;}
        Homeward();
        Pending=Blocking=false;
        Health=100;
        Grace=8;
        Drawing=false;
        Charge=0;
        Threat=-1;
        for(auto& Other:Herd){Other.Alert=Other.Windup=0;Other.Goal=Other.Pos;}
        Tell(TEXT("Back at camp   /   Gear kept   /   G for Explore"),4);
        return false;
    }
    return true;
}
