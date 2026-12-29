#pragma once
#include "CoreMinimal.h"

namespace Talents
{
    // Keys are also the saved collection IDs. The hundreds digit in a
    // family is the same build index used to scale its mesh and collision.
    constexpr int Crown=3999;
    enum Tactic { Guardian, Hunter, Support, Explorer, Stay };
    inline const TCHAR* StanceName(int N){
        const TCHAR* Names[]={TEXT("Guardian"),TEXT("Hunter"),TEXT("Support"),TEXT("Explorer"),TEXT("Stay")};
        return Names[FMath::Clamp(N,0,4)];
    }
    inline const TCHAR* Purpose(int N){
        const TCHAR* Lines[]={TEXT("Stay close and intercept threats."),TEXT("Chase enemies farther from you."),TEXT("Hang back, heal and protect."),TEXT("Point out ore, animals and crypts."),TEXT("Defend the summoning spot.")};
        return Lines[FMath::Clamp(N,0,4)];
    }
    inline const TCHAR* Ultimate(int Key){
        const TCHAR* Names[]={TEXT("Inferno Trails"),TEXT("Boulder Bash"),TEXT("Wind Sprint"),TEXT("Wild Sanctuary"),TEXT("Tidal Surge"),TEXT("Fortress Charge"),TEXT("Spine Quake"),TEXT("Earthbreaker"),TEXT("Glacial Stampede"),TEXT("Eye of the Storm")};
        return Key==Crown?TEXT("Falling Kingdom"):Names[Key/500];
    }
    inline const TCHAR* UltimateInfo(int Key){
        const TCHAR* Lines[]={TEXT("Fiery foxes strike the pack"),TEXT("Launch and stun nearby foes"),TEXT("Dodge and scatter threats"),TEXT("Restore both to full health"),TEXT("Heal and push back enemies"),TEXT("Block attacks for 8 seconds"),TEXT("Pierce nearby enemies"),TEXT("Smash the ground in a wide ring"),TEXT("Freeze and knock enemies back"),TEXT("Call lightning on your foes")};
        return Key==Crown?TEXT("Meteors strike nearby enemies"):Lines[Key/500];
    }
    // Screen coordinates, clockwise from the top.
    inline FVector2D Direction(int Slot){
        const double Angle=(Slot==4?0:Slot==1?1:Slot==3?2:Slot==2?3:4)*2*PI/5;
        return {FMath::Sin(Angle),-FMath::Cos(Angle)};
    }
    enum School { Fire, Wind, Stone, Tide };
    inline const TCHAR* Element(int E){
        static const TCHAR* Names[]={TEXT("Fire"),TEXT("Wind"),TEXT("Stone"),TEXT("Tide")};
        return Names[E&3];
    }
    inline int Affinity(int Key){
        constexpr int Schools[]={Fire,Stone,Wind,Tide,Tide,Stone,Stone,Fire,Tide,Wind,Stone,Fire,Fire,Tide,Wind,Fire,Stone,Wind,Wind,Fire,Tide,Stone,Wind};
        return Schools[FMath::Clamp(Key/500,0,22)];
    }
    inline int Percent(int Attack,int Defense){
        return (Attack+1)%4==Defense?150:(Defense+1)%4==Attack?60:100;
    }
    struct Profile
    {
        int Key,Kind,Build,Mark,Coat,Type,Power;
        int Level=1;
        explicit Profile(int Id,int Experience=1):Key(Id),Kind(Id/500),Build(Id%500/100),Mark(Id%10),Coat(Id/10%10),Type(Affinity(Id)){
            constexpr int Base[]={68,82,52,94,146,142,137,154,149,56,90,140,78,78,72,104,130,90,198,112,112,112,112};
            Level=Experience;
            Power=FMath::RoundToInt((Base[Kind]+Build*(Kind>=4 && Kind<=8?18:10))*(1+.065f*(Level-1)));
        }
        const TCHAR* SizeName() const{
            static const TCHAR* Names[]={TEXT("Tiny"),TEXT("Small"),TEXT("Medium"),TEXT("Large"),TEXT("Huge")};
            return Names[Build];
        }
        const TCHAR* Trait() const{
            static const TCHAR* Traits[]={TEXT("Quick"),TEXT("Fierce"),TEXT("Farshot"),TEXT("Nimble"),TEXT("Hardy"),
                TEXT("Gentle"),TEXT("Dazing"),TEXT("Bold"),TEXT("Watchful"),TEXT("Wild")};
            return Traits[Mark];
        }
        const TCHAR* Name(int Slot) const{
            static const TCHAR* Names[][4]={
                {TEXT("Coal bite"),TEXT("Foxfire"),TEXT("Smoke veil"),TEXT("Warm den")},
                {TEXT("Horn rush"),TEXT("Crag kick"),TEXT("Wool wall"),TEXT("Hill herbs")},
                {TEXT("Heel kick"),TEXT("Dust spiral"),TEXT("Sidestep"),TEXT("Clover snack")},
                {TEXT("Antler toss"),TEXT("Mist call"),TEXT("Briar fence"),TEXT("Spring dew")},
                {TEXT("Tail wave"),TEXT("Lake surge"),TEXT("Canopy"),TEXT("Rain song")},
                {TEXT("Triple horn"),TEXT("Rock rush"),TEXT("Frill guard"),TEXT("Fern feast")},
                {TEXT("Spike swing"),TEXT("Plate quake"),TEXT("Plate wall"),TEXT("Sun bask")},
                {TEXT("Furnace jaw"),TEXT("Roar blast"),TEXT("King stance"),TEXT("Second wind")},
                {TEXT("Tusk lift"),TEXT("Ice spray"),TEXT("Fur mantle"),TEXT("Snow spring")},
                {TEXT("Talon dive"),TEXT("Wing gust"),TEXT("Feather veil"),TEXT("Moon song")}
            };
            return Key==Crown && Slot==0?TEXT("Starfall"):Names[Kind][Slot];
        }
        int Magic() const{return Coat<7?Type:(Type+Coat-6)%4;}
        int Reach() const{
            constexpr int Range[]={10,5,8,11,12,6,7,9,11,15};
            return Range[Kind]+(Mark==2?4:0)+Coat%3;
        }
        int Cool(int Slot) const{
            if(Key==Crown && !Slot)return 30;
            return (Slot<2?4+Build+Slot:11+Build)+(Mark==9?2:Mark==0?-1:0);
        }
        int Ward() const{return 2+(Level-1)/6+Power/65+(Kind==1||Kind==5||Kind==6)+(Mark==4?2:Mark==8?1:0);}
        int Heal() const{return 12+Level-1+Power/5+(Kind==2||Kind==3||Kind==4?12:0)+(Mark==5?10:0);}
        int Stagger() const{return 1+(Kind==1||Kind==7||Kind==8)+(Mark==6);}
        float Interval() const{return .73f+Build*.13f+(Kind>=4 && Kind<=8?.48f:0.f)-(Mark==3?.18f:0.f);}
        int Hit(int Slot,int Defense,int HP) const{
            if(Key==Crown && !Slot)return HP;
            int Base=Slot<0?16:Slot==0?95:Kind==9?85:55;
            if(Slot==1)Base+=Coat*2;
            int Bonus=(Mark==9?22:Mark==1 && Slot==0?18:Mark==7 && Slot==1?20:0);
            int E=Slot==1?Magic():Type;
            return FMath::Max(1,FMath::RoundToInt(Power*(Base+Bonus)*Percent(E,Defense)/10000.f));
        }
        FString Info(int Slot,int Rank=0) const{
            int Damage=Hit(Slot,Slot==1?Magic():Type,0);if(Key!=Crown)Damage+=Damage*Rank/12;
            if(Key==Crown && !Slot)return TEXT("One hit KO   /   close   /   30s");
            if(Slot==0){
                static const TCHAR* Extras[]={TEXT("Drain"),TEXT("Stun 2s"),TEXT("Dodge"),TEXT("+12 HP"),TEXT("Area stun"),TEXT("Guard"),TEXT("Splash"),TEXT("Finish"),TEXT("Stun 3s"),TEXT("Double")};
                return FString::Printf(TEXT("%d dmg   /   close   /   %s   /   %ds"),Damage,Extras[Kind],Cool(0));
            }
            if(Slot==1)return FString::Printf(TEXT("%s   %d dmg   /   %dm   /   %ds stun   /   %ds"),Element(Magic()),Damage,Reach(),Stagger(),Cool(1));
            if(Slot==2)return FString::Printf(TEXT("Protect for %.2gs   /   %ds"),Ward()+Rank*.25,Cool(2));
            return FString::Printf(TEXT("Heal both +%d HP   /   %ds"),Heal()+3*Rank,Cool(3));
        }
    };
}