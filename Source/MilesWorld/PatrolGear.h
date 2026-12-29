#pragma once
#include "Vale.h"

namespace Vale {
    // Same equipment types, with shorter reach and slower attacks than the player.
    struct PatrolGear {
        int Weapon, Damage;
        float Reach, Draw, Recovery;
        PatrolGear(const Critter& A,int Id){
            int Role=(Id-53)%8;
            Weapon=Role==1?Lance:Role==2 && A.KitTier>=3?Hammer:Role==3 && A.KitTier>=2?Bow:Blade;
            switch(Weapon){
            case Lance:Damage=22;Reach=3.2f;Draw=.55f;Recovery=.96f;break;
            case Bow:Damage=16;Reach=9;Draw=.96f;Recovery=1.38f;break;
            case Hammer:Damage=38;Reach=1.9f;Draw=.88f;Recovery=1.4f;break;
            default:Damage=A.KitTier>=5?23:16;Reach=1.75f;Draw=.46f;Recovery=.92f;break;
            }
            if(A.Crowned)Damage+=3;
        }
    };
}
