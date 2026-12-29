#pragma once

// Logical Lantern coordinates shared by the HUD, pointer and capture tests.
namespace CompanionUI
{
    struct Area
    {
        int X,Y,W,H;
        bool Contains(float A,float B) const {return A>=X && A<X+W && B>=Y && B<Y+H;}
    };
    inline Area Bounds(int Id)
    {
        switch(Id){
        case 1:return {236,-85,164,44};
        case 9:return {414,-85,108,44};
        case 4:return {-508,0,44,44};
        case 5:return {-224,0,44,44};
        case 6:return {-458,0,228,44};
        case 7:return {-508,349,84,38};
        case 8:return {-264,349,84,38};
        case 2:return {-508,455,160,56};
        case 3:return {-340,455,160,56};
        case 30:return {-114,409,296,58};
        case 31:return {194,409,306,58};
        case 33:return {-508,395,328,42};
        case 32:return {-114,478,614,37};
        default:
            if(Id>=10 && Id<15)return {-508,51+59*(Id-10),328,54};
            if(Id>=20 && Id<24)return {-114+312*(Id%2),215+92*((Id-20)/2),302,84};
            return {0,0,0,0};
        }
    }
}
