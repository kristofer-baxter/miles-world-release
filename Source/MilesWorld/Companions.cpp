#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "Talents.h"
#include "CompanionLayout.h"

const TCHAR* AValePawn::Lesson(int Key,int N)
{
    return Talents::Profile(Key).Name(FMath::Clamp(N,0,3));
}
TArray<int> AValePawn::BookRows() const
{
    TArray<int> Rows;
    for(int I=Data->Collection.Num()-1;I>=0;I--)
        if(FamilyFilter<0 || Data->Collection[I]/500==FamilyFilter)Rows.Add(I);
    return Rows;
}

int AValePawn::BookHit(float X,float Y) const
{
    auto Hit=[&](int Id){return CompanionUI::Bounds(Id).Contains(X,Y);};
    if(Hit(9))return 9;
    if(Hit(2))return 2;
    if(Hit(3))return 3;
    if(Data->Collection.IsEmpty())return -1;
    if(Hit(1))return 1;
    if(Hit(33) && !GuidePage)return 33;
    for(int Id=4;Id<=8;Id++)if(Hit(Id))return Id;
    for(int Id=10;Id<15;Id++)if(Hit(Id))return Id;
    if(GuidePage || !Data->Collection.IsValidIndex(Data->Chosen))return -1;
    for(int Id=20;Id<24;Id++)if(Hit(Id))return Id;
    if(Hit(30))return 30;
    if(Hit(31))return 31;
    if(Hit(32) && Partner>=0 && Data->Collection[Data->Chosen]!=Partner)return 32;
    return -1;
}

void AValePawn::BookAction(int Action)
{
    if(Action<0)return;
    if(Action==9){Open(0);return;}
    if(Action==1){if(Data->Collection.Num())GuidePage=!GuidePage;return;}
    if(Action==2 || Action==3){
        if(CubeFlight){Tell(TEXT("Let the cube land first"));return;}
        Open(0);
        if(Action==2)Invite();
        CubeMode=1;return;
    }
    if(Action>=4 && Action<=6){
        if(Data->Collection.IsEmpty())return;
        // Only offer families that have companions to inspect.
        do{
            FamilyFilter=Action==6?-1:(FamilyFilter+1+(Action==4?10:1))%11-1;
        }while(FamilyFilter>=0 && !Data->Collection.ContainsByPredicate(
            [this](int Id){return Id/500==FamilyFilter;}));
        BookPage=0;
        BookAction(10);
        return;
    }
    auto Rows=BookRows();
    int Pages=FMath::Max(1,(Rows.Num()+4)/5);
    if(Action==7 || Action==8){
        if(Pages>1){BookPage=(BookPage+Pages+(Action==7?-1:1))%Pages;BookAction(10);}
        return;
    }
    if(Action>=10 && Action<=14){
        int Row=5*BookPage+Action-10;
        if(Rows.IsValidIndex(Row)){Data->Chosen=Rows[Row];GuidePage=0;Dirty=true;Sound(true,Vale::Mint);}
        return;
    }
    if(!Data->Collection.IsValidIndex(Data->Chosen))return;
    int Key=Data->Collection[Data->Chosen];
    if(Action>=20 && Action<24){
        Data->Lessons.Add(Key,Action-20);Dirty=true;GuidePage=0;
        Sound(true,Vale::Gold);
    }
    if(Action==30 && !CubeFlight && PetRest<=0){
        Open(0);
        if(Key==Partner)ThrowCube(true);else CubeMode=2;
    }
    if(Action==33)SetStance(Key,(Stance(Key)+1)%5);
    if(Action==31 && Partner==Key && Remaining(Key,Data->Lessons.FindRef(Key))<=0 && (Survival || Data->Lessons.FindRef(Key)>=2)){
        Open(0);CommandMove=true;
    }
    if(Action==32 && Partner>=0){
        Data->Chosen=Data->Collection.IndexOfByKey(Partner);
        FamilyFilter=-1;BookPage=(Data->Collection.Num()-1-Data->Chosen)/5;GuidePage=0;Dirty=true;
    }
}

void AValePawn::Roster(APlayerController* PC)
{
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    if(Press(EKeys::O)){Open(0);return;}
    int W,H;PC->GetViewportSize(W,H);
    Vale::Layout Layout(W,H);
    float X=0,Y=0;
    Hover=Pointer(PC,X,Y)?BookHit((X-Layout.CX)/Layout.S,(Y-Layout.Top)/Layout.S):-1;
    if(Press(EKeys::PageUp)||Press(EKeys::PageDown)){BookAction(Press(EKeys::PageUp)?7:8);return;}
    if(Press(EKeys::LeftBracket)||Press(EKeys::RightBracket)){BookAction(Press(EKeys::LeftBracket)?4:5);return;}
    if(Press(EKeys::LeftMouseButton)){BookAction(Hover);return;}
    if(Press(EKeys::T) && !GuidePage){BookAction(33);return;}
    if(Press(EKeys::F) && Partner>=0){BookAction(32);return;}
    if(Press(EKeys::H)){BookAction(1);return;}
    if(Press(EKeys::B)){BookAction(2);return;}
    if(Press(EKeys::Z)){BookAction(3);return;}
    int Step=Press(EKeys::Right)+Press(EKeys::Down)+Press(EKeys::MouseScrollDown)
            -Press(EKeys::Left)-Press(EKeys::Up)-Press(EKeys::MouseScrollUp);
    if(Step){
        auto Rows=BookRows();
        if(Rows.Num()){
            int N=(FMath::Max(0,Rows.IndexOfByKey(Data->Chosen))+Rows.Num()+Step)%Rows.Num();
            BookPage=N/5;BookAction(10+N%5);
        }
    }
    if(GuidePage || Data->Collection.IsEmpty()){
        if(Press(EKeys::Enter))BookAction(2);
        return;
    }
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
    for(int I=0;I<4;I++)if(Press(Keys[I]))BookAction(20+I);
    if(Press(EKeys::Enter)||Press(EKeys::Y))BookAction(30);
    if(Press(EKeys::L))BookAction(31);
}

void AValePawn::ThrowCube(bool Release)
{
    using namespace Vale;
    if(CubeFlight)return;
    if(Release && PetRest>0){Tell(TEXT("Team resting"));return;}
    if(Release && !Data->Collection.IsValidIndex(Data->Chosen)){Tell(TEXT("Aim at wildlife and press Z to catch"));return;}
    int Key=Release?Data->Collection[Data->Chosen]:-1;
    if(Release && Partner==Key){Stow(44);Partner=-1;Tell(TEXT("Back in the cube"));return;}
    if(!CapsuleArt){
        CapsuleArt=NewObject<UProceduralMeshComponent>(this);
        CapsuleArt->SetCollisionEnabled(ECollisionEnabled::NoCollision);CapsuleArt->RegisterComponent();
        Mesh M;
        M.Box(FVector::ZeroVector,FVector(12),FColor(5,68,64,30));
        for(int X:{-1,1})for(int Y:{-1,1})for(int Z:{-1,1})
            M.Box(FVector(X,Y,Z)*10,FVector(3),FColor(237,153,23,78));
        for(int I=0;I<3;I++){
            FVector Half(4);Half[I]=13;
            M.Box(FVector::ZeroVector,Half,FColor(45,255,174,255));
        }
        M.Finish(CapsuleArt,0,Land);
    }
    CubeFlight=true;CubeKey=Key;CubeAge=0;
    CubePos=Data->Feet+FVector(0,0,1.55);
    CubeVel=Data->Look.Vector()*(Release?13.:26.)+FVector(0,0,Release?2.:1.);
    CapsuleArt->SetWorldLocation(CubePos*100);CapsuleArt->SetVisibility(true);
    Sound(true,Gold);
}

void AValePawn::Catch(int Id)
{
    auto& Wild=Herd[Id];
    if(Id>=38 || Wild.Pos.Z<0)return;
    int Key=Wild.Kind*500+Wild.Variant;
    Data->Chosen=Data->Collection.AddUnique(Key);
    CompleteStep(4);
    Dirty=true;
    Burst(FIntVector(FMath::FloorToInt32(Wild.Pos.X),FMath::FloorToInt32(Wild.Pos.Y),int(Wild.Pos.Z)),Vale::Mint,false);
    Stow(Id);Wild.Wait=24;Wild.Alert=Wild.Windup=0;
    if(Threat==Id)Threat=-1;
    if(LastHit==Id)TargetTime=0;
    Effect(Sfx::Catch);
    Tell(FString::Printf(TEXT("Caught %s #%03d!    %s"),Key==Talents::Crown?TEXT("Starcrown Rex"):Family(Wild.Kind),Wild.Variant+1,PadActive?TEXT("Down   Companions"):TEXT("O   Train     Y   Summon")),3);
}

bool AValePawn::SendOut(int Key,FVector Point)
{
    if(!Data->Collection.Contains(Key))return false;
    if(PetRest>0){Tell(TEXT("Your team needs a short rest"));return false;}
    if(Herd.Num()<=44)Herd.SetNum(45);
    auto& Pet=Herd[44];
    auto Old=Pet;
    Pet=Vale::Critter();
    Pet.Kind=Key/500;Pet.Variant=Key%500;
    bool Big=Pet.Kind>=4 && Pet.Kind<=8;
    Pet.Scale=(Big?1.8f:1.f)*(.82f+.09f*(Pet.Variant/100));
    Pet.Health=Old.Pos.Z>=0 && Key==Partner?Old.Health:Pet.MaxHealth();
    Species(Pet.Kind,Pet.Variant,44);
    for(int N=0;N<40;N++){
        FVector Candidate=Point+FRotator(0,N*137.5,0).Vector()*(N*.145);
        for(int J=0;J<=10;J++){
            double Z=FMath::FloorToDouble(Point.Z)+4-J;
            Candidate.Z=Z;
            if(Z<1 || Z>=Vale::Height)continue;
            int B=At({FMath::FloorToInt32(Candidate.X),FMath::FloorToInt32(Candidate.Y),int(Z)-1});
            if(!B || B==Vale::Needles || B==Vale::Honey)continue;
            if(!Fit(44,Candidate,(Data->Feet-Candidate).Rotation().Yaw,true))continue;
            if(Partner!=Key && Celebration>0){
                Celebration=0;
                if(Halo)Halo->SetVisibility(false);
            }
            Partner=Key;PostPoint=Candidate;Pet.Detour=0;
            Queued=Requested=Recommended=RecentMove=-1;
            AutoWait=.35f;RecentTime=0;ScoutDelay=1;
            CancelCommands();
            for(int I=132;I<135;I++){Wildlife[I]->SetVisibility(true);Wildlife[I]->SetWorldLocation(Candidate*100);}
            Tell(PadActive?TEXT("Tap L for help    /    Hold L and aim with the right stick"):TEXT("Tap L for help    /    Hold L and move the mouse"),3);
            Effect(Sfx::Summon);
            return true;
        }
    }
    Pet=MoveTemp(Old);
    if(Partner>=0)Species(Pet.Kind,Pet.Variant,44);else Stow(44);
    Tell(TEXT("Find wider, level ground to summon"));return false;
}

void AValePawn::PartnerTick(float Dt,bool Trigger)
{
    using namespace Vale;
    if(CubeFlight){
        CubeAge+=Dt;
        CubeVel.Z-=Dt*12;
        FVector End=CubePos+CubeVel*Dt,Impact;
        bool Hit=Strike(CubePos,End,.16,Impact,0,CubeKey>=0,-77);
        CubePos=Hit?Impact:End;
        CapsuleArt->SetWorldLocationAndRotation(CubePos*100,FRotator(CubeAge*580,CubeAge*370,0));
        if(Hit || CubeAge>=(CubeKey<0?.83f:.57f)){
            CapsuleArt->SetVisibility(false);CubeFlight=false;
            if(CubeKey>=0)SendOut(CubeKey,CubePos);
            else if(!Hit)Tell(TEXT("Aim at an animal and try Z again"));
        }
    }
    PartnerTime+=Dt;
    AutoWait-=Dt;RecentTime-=Dt;QueueLife-=Dt;
    if(QueueLife<=0)Queued=-1;
    PetRest=FMath::Max(0.f,PetRest-Dt);
    CounterDelay=FMath::Max(0.f,CounterDelay-Dt);
    if(Partner<0 || FallenScout() || HostPaused){Requested=Queued=-1;return;}
    auto& Pet=Herd[44];
    const int Mode=Stance(Partner);
    bool Stay=Mode==Talents::Stay;
    const bool Big=Pet.Kind>=4 && Pet.Kind<=8;
    // Use yaw only so looking up and digging down never pull the pet into the camera.
    const FVector Forward=FRotator(0,Data->Look.Yaw,0).Vector();
    const FVector Right(-Forward.Y,Forward.X,0);
    const double Side=FVector::DotProduct(Pet.Pos-Data->Feet,Right)<0?-1.:1.;
    const FVector Flank=Right*Side*(Big?4.5:1.85);
    FVector Trail=Data->Feet-Forward*(Big?4.5:2.35)+Flank;
    // When the player turns around, walk around their shoulder instead of through the camera.
    if(FVector::DotProduct(Pet.Pos-Data->Feet,Forward)>0 &&
       FMath::Abs(FVector::DotProduct(Pet.Pos-Data->Feet,Right))<Flank.Size()*.75)
        Trail=Data->Feet+Flank*1.45;
    if(FVector::Dist(Pet.Pos,Data->Feet)>28){
        if(!Stay && !SendOut(Partner,Data->Feet-Forward*(Big?4.5:2.35)+Flank)){Stow(44);Partner=-1;}
        Requested=Queued=Recommended=-1;
        return;
    }
    ScoutFind(Dt);
    Earn(Dt*.35f);
    const Talents::Profile Kit(Partner,Rank(Partner));
    const int Preferred=FMath::Clamp(Data->Lessons.FindRef(Partner),0,3);
    if(Trigger)Requested=Preferred;
    int Nearby=0,Enemy=PickEnemy(Nearby);
    const bool Support=Mode==Talents::Support;
    double Range=Enemy<0?1.e6:FVector::Dist(Pet.Pos,Herd[Enemy].Pos);
    bool Danger=Enemy>=0 && ((!Equipped && Nearby>0) || Nearby>=2 || Herd[Enemy].Windup>0 || Health<48);
    auto Ready=[&](int Slot){return Remaining(Partner,Slot)<=0;};
    bool Wounded=Health<(Support?85:61) || Pet.Health<Pet.MaxHealth()*.58;
    bool Area=Pet.Kind==4 || Pet.Kind==6;
    Recommended=-1;
    if(Wounded && Ready(3))Recommended=3;
    else if(Danger && Grace<=0 && Ready(2) && (Health<48 || Support || Mode==Talents::Guardian))Recommended=2;
    else if(Enemy>=0){
        if(Range<4 && Ready(0) && (Preferred==0 || (Nearby>=2 && Area) || Partner==Talents::Crown))Recommended=0;
        else if(Range<Kit.Reach()+1 && Ready(1))Recommended=1;
        else if(Ready(0) && (!Support || Range<4))Recommended=0;
        else if(Grace<=0 && Ready(2) && Danger)Recommended=2;
    }
    if(Requested==-2){
        Requested=Recommended;
        if(Requested<0 && Ready(3) && (Health<100 || Pet.Health<Pet.MaxHealth()))Requested=3;
        if(Requested<0 && Ready(2) && Grace<=0)Requested=2;
        if(Requested<0)Tell(TEXT("No move needed right now"));
    }
    if(Requested>=0){
        Queued=-1;
        if(Requested==4){
            if(FinishMove(Enemy)){RecentTime=1.85f;RecentMove=4;Enemy=-1;Recommended=-1;AutoWait=1;}
        }else if(!Ready(Requested))Tell(TEXT("That move is recharging"));
        else if(Requested<2 && Enemy<0)Tell(Survival?TEXT("No threat in reach"):TEXT("Attacks need Survive mode"));
        else {Queued=Requested;QueueLife=3.5f;}
        Requested=-1;
    }
    if(Queued>=0 && Queued<2 && Enemy<0)Queued=-1;
    bool Manual=Queued>=0;
    int MoveId=Manual?Queued:(AutoWait<=0 && !CommandWheel && !CommandHeld?Recommended:-1);
    bool Special=MoveId>=0;
    bool Ranged=MoveId==1 && Special;
    FVector Destination=Stay?PostPoint:Trail;
    if(Enemy>=0){
        FVector ToFoe=(Herd[Enemy].Pos-Data->Feet).GetSafeNormal2D();
        if(Support && !Manual && Range>3 && MoveId!=0)Destination=Trail;
        else if(Mode==Talents::Guardian && (Pet.Kind==8 || !Equipped) && Range>4 && !Manual && MoveId!=0)
            Destination=Data->Feet+ToFoe*3.5+FVector(-ToFoe.Y,ToFoe.X,0)*Side*(Big?2.8:1.5);
        else{
            Destination=Herd[Enemy].Pos;
            if(Pet.Kind==0 && Range>3.6)Destination+=FVector(-ToFoe.Y,ToFoe.X,0)*1.7;
        }
    }
    FVector Delta=Destination-Pet.Pos;
    bool Moving=false;
    float Yaw=FMath::FixedTurn(Pet.Turn,float((Enemy>=0?Herd[Enemy].Pos-Pet.Pos:Delta).Rotation().Yaw),Dt*250.f);
    const bool InWater=Submerged(Pet.Pos);
    if(Delta.Size2D()>(Ranged?Kit.Reach()*.75:Enemy>=0?1.:Stay?.5:.85)){
        double Travel=Dt*(InWater?.72:1.)*(Enemy>=0?6.:Delta.Size2D()>6?9.:5.2);
        Moving=SteerAnimal(44,Delta.GetSafeNormal2D(),FMath::Min(Travel,Delta.Size2D()),Yaw,false,Stay);
    }else Advance(44,Pet.Pos,Yaw);
    Pet.Phase+=Moving?Dt*13:0;
    Pet.Bite-=Dt;Pet.CallIn-=Dt;
    int TrainingLevel=Special?Mastery(Partner,MoveId):0;
    bool Used=false;
    if(Special && MoveId==2){if(Enemy>=0)Earn(12);Grace=FMath::Max(Grace,float(Kit.Ward())+.25f*TrainingLevel);Used=true;}
    if(Special && MoveId==3){if(Health<100 || Pet.Health<Pet.MaxHealth())Earn(14);Health=FMath::Min(100.f,Health+Kit.Heal()+TrainingLevel*3);Pet.Health=FMath::Min(Pet.MaxHealth(),Pet.Health+Kit.Heal()+TrainingLevel*3);Used=true;}
    if(Enemy>=0){
        auto& Foe=Herd[Enemy];
        FVector AimPoint=Foe.Bounds.GetCenter(),Away=Pet.Bounds.GetClosestPointTo(AimPoint),Contact=Foe.Bounds.GetClosestPointTo(Away),Hit;
        double Gap=FVector::Dist(Away,Contact);
        if(!Strike(Away,Contact,0,Hit,0,true)){
            bool Skill=Special && MoveId<2 && Gap<=(MoveId?Kit.Reach():3.5);
            if(Skill || (Gap<1.6 && Pet.Bite<=0)){
                int FoeKey=Foe.Kind*500+Foe.Variant;
                int Damage=Kit.Hit(Skill?MoveId:-1,Talents::Affinity(FoeKey),Foe.Health);
                if(Skill && Partner!=Talents::Crown)Damage+=TrainingLevel*Damage/12;
                TeamGain(Skill?13:6);
                if(Partner!=Talents::Crown || !Skill || MoveId!=0)Damage=Foe.Absorb(Damage,Pet.Pos);
                Foe.Health=FMath::Max(0,Foe.Health-Damage);
                Earn(Skill?14:4);
                if(Skill && MoveId==1){Foe.Bite=FMath::Max(Foe.Bite,float(Kit.Stagger()));Foe.Windup=0;}
                Pet.Bite=Kit.Interval();Used|=Skill;
                if(Skill && !MoveId){
                    // Each family contact technique has a distinct payoff.
                    switch(Pet.Kind){
                    case 0:Pet.Health=FMath::Min(Pet.MaxHealth(),Pet.Health+Damage/4);break;
                    case 1:Foe.Bite=2.f;Foe.Windup=0;break;
                    case 2:Grace=FMath::Max(Grace,1.6f);break;
                    case 3:Health=FMath::Min(100.f,Health+12);break;
                    case 4:case 6:
                        for(int J=0;J<44;J++){
                            auto& Other=Herd[J];
                            if(J==Enemy || !Rival(J) || Other.Pos.Z<0 || Other.Rising>0 || Other.Alert<=0 || FVector::Dist(Other.Pos,Contact)>5)continue;
                            FVector SplashHit;
                            if(Strike(Contact,Other.Bounds.GetCenter(),0,SplashHit,0,true))continue;
                            if(Pet.Kind==4){Other.Bite=3;Other.Windup=0;}
                            else Other.Health=FMath::Max(1,Other.Health-Damage/3);
                        }
                        break;
                    case 5:Grace=FMath::Max(Grace,2.f);break;
                    case 7:if(Foe.Health<Foe.MaxHealth()/4)Foe.Health=0;break;
                    case 8:Foe.Bite=3;Foe.Windup=0;break;
                    case 9:Pet.Bite=.12f;break;
                    }
                }
                const int Colors[]={Ruby,Mint,Granite,Frost};
                Burst(FIntVector(int(Contact.X),int(Contact.Y),int(Contact.Z)),Colors[Skill && MoveId==1?Kit.Magic():Kit.Type],false);
                Effect(Skill && MoveId==1?Sfx::Magic:Sfx::Bite);
                if(Foe.Health<=0){
                    TeamGain(9);Earn(18);TrapHit(Enemy,1);
                }else if(Gap<1.6 && !Skill && CounterDelay<=0 && Grace<=0 && Foe.Bite<=0){
                    // A nearby foe can retaliate. It spends its bite, so it cannot
                    // also hit the player during this exchange.
                    CounterDelay=2.2f;
                    Foe.Bite=1.f;Foe.Windup=0;
                    Pet.Health-=Talents::Profile(FoeKey).Hit(-1,Kit.Type,Pet.Health);
                    if(Pet.Health<=0){
                        Stow(44);Partner=-1;PetRest=12;
                        Tell(TEXT("Back in the cube!   Team rests for 12 seconds"),3);
                        return;
                    }
                }
            }
        }
    }
    if(Used){
        Queued=-1;AutoWait=1.35f;
        SkillEnd.Add(Partner*4+MoveId,PartnerTime+Kit.Cool(MoveId));
        if(MoveId>=2 && Enemy>=0)TeamGain(9);
        if(Enemy>=0 || (MoveId==3 && Wounded)){
            int& PracticeCount=Data->Training.FindOrAdd(Partner*4+MoveId);
            PracticeCount=FMath::Min(20,PracticeCount+1);Dirty=true;
        }
        Recommended=-1;RecentMove=MoveId;RecentTime=1.5f;
        if(MoveId>=2)Effect(MoveId==2?Sfx::Ward:Sfx::Mend);
        if(Manual)Tell(Kit.Name(MoveId));
        Burst(FIntVector(int(Pet.Pos.X),int(Pet.Pos.Y),int(Pet.Pos.Z)),Gold,false);
    }
    FRotator Facing(0,Pet.Turn,0);
    FVector Base=Pet.Pos*100;
    if(InWater)Base.Z+=2.5*FMath::Sin(NatureTime*5);
    double Hop=FMath::Clamp((Pet.Bite-Kit.Interval()+.3f)/.3f,0.f,1.f);
    Wildlife[132]->SetWorldLocationAndRotation(Base+FVector(0,0,Hop*8),Facing);
    for(int J=0;J<2;J++){
        double T=Moving?FMath::Sin(Pet.Phase)*(J?1:-1):0;
        if(InWater)T=FMath::Sin(NatureTime*10+J*PI)*(Moving?.75:.22);
        Wildlife[133+J]->SetWorldLocationAndRotation(Base+Facing.RotateVector(FVector(T*(Big?23:6),0,FMath::Max(0.,T)*5)),Facing);
    }
}
