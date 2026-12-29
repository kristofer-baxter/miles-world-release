#include "Vale.h"

namespace Vale
{
// 1 wood, 2 stone, 3 fiber, 4 wild shards. Zero is an empty cell.
const Recipe Book[Plans]={
    {TEXT("Stone sword"),TEXT("35 damage"),TEXT("020121020")},
    {TEXT("Sun spear"),TEXT("44 damage   /   two hands"),TEXT("002010100")},
    {TEXT("Ranger bow"),TEXT("15 - 60 damage"),TEXT("013103013")},
    {TEXT("Cedar shield"),TEXT("Hold R   /   front guard"),TEXT("111030010")},
    {TEXT("Trail helmet"),TEXT("10% protection"),TEXT("222030000")},
    {TEXT("Stone cuirass"),TEXT("25% protection"),TEXT("232212232")},
    {TEXT("Ridge boots"),TEXT("10% protection"),TEXT("000303202")},
    {TEXT("Wild edge"),TEXT("+25% weapon damage"),TEXT("424010424")},
    {TEXT("Titan weave"),TEXT("+10% armor protection"),TEXT("444323444")},
    {TEXT("Copper maul"),TEXT("105 damage   /   two hands"),TEXT("555141010")},
    {TEXT("Splitshot bow"),TEXT("Three arrows   /   needs bow"),TEXT("563103563")},
    {TEXT("Ruby edge"),TEXT("53 damage   /   needs sword"),TEXT("060565040")},
    {TEXT("Sun shield"),TEXT("Stuns on block   /   needs shield"),TEXT("555464050")},
    {TEXT("Violet staff"),TEXT("38 damage   /   night light"),TEXT("046014100")}
};

int Recipe::Cost(int Type) const
{
    int N=0;
    for(int J=0;J<9;J++)N+=Pattern[J]==TEXT('0')+Type;
    return N;
}
}

bool AValePawn::Affordable(int I) const
{
    const auto& B=Vale::Book[I];
    if((I==Vale::Forge && !Own(Vale::SwordPlan)) || (I==Vale::Bulwark && !Own(Vale::Shield)) || (I==Vale::VolleyPlan && !Own(Vale::BowPlan)))return false;
    return Data->Metal>=B.Cost(5) && Data->Gems>=B.Cost(6) && Data->Wood>=B.Cost(1) && Data->Stone>=B.Cost(2) && Data->Fiber>=B.Cost(3) && Data->Shards>=B.Cost(4);
}

void AValePawn::SetGrid(int I)
{
    for(int J=0;J<9;J++)Grid[J]=I<0?0:Vale::Book[I].Pattern[J]-TEXT('0');
}

int AValePawn::Match() const
{
    for(int I=0;I<Vale::Plans;I++)
    {
        int J=0;
        while(J<9 && Grid[J]==Vale::Book[I].Pattern[J]-TEXT('0'))J++;
        if(J==9)return I;
    }
    return -1;
}

void AValePawn::Workshop(APlayerController* PC)
{
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    if(Press(EKeys::C)){Open(0);return;}
    static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    for(int I=0;I<9;I++)if(Press(Keys[I]))SetGrid(I);
    if(Press(EKeys::Delete))SetGrid(-1);
    if(Press(EKeys::Enter))Craft(Match());
    int W,H;float X,Y;PC->GetViewportSize(W,H);
    Vale::Layout L(W,H);
    Hover=-1;
    if(!Pointer(PC,X,Y))return;
    X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S;
    bool Click=Press(EKeys::LeftMouseButton);
    if(X>=-435 && X<-199 && Y>=63 && Y<441)
    {
        Hover=int((Y-63)/27);
        if(Click)SetGrid(Hover);
    }
    if(X>=-165 && X<405 && Y>=63 && Y<121 && Click)Paint=1+int((X+165)/95);
    if(X>=-165 && X<63 && Y>=153 && Y<381)
    {
        int Cell=int((X+165)/76)+3*int((Y-153)/76);
        Hover=20+Cell;
        if(Click)Grid[Cell]=Paint;
        if(Press(EKeys::RightMouseButton))Grid[Cell]=0;
    }
    if(Click && X>=-165 && X<63 && Y>=391 && Y<432)SetGrid(-1);
    if(Click && X>=136 && X<410 && Y>=332 && Y<382)Craft(Match());
}

void AValePawn::Craft(int I)
{
    using namespace Vale;
    if(!Survival || I<0 || I>=Plans || Own(I) || Match()!=I)return;
    if(!Affordable(I)){Sound(false,Loam);return;}
    if(Visiting){CampAction(Request::Make,FIntVector::ZeroValue,I);return;}
    const auto& B=Book[I];
    Data->Wood-=B.Cost(1);Data->Stone-=B.Cost(2);Data->Fiber-=B.Cost(3);Data->Shards-=B.Cost(4);
    Data->Metal-=B.Cost(5);Data->Gems-=B.Cost(6);
    Data->Made|=1<<I;
    if(I==MaulPlan || I==VolleyPlan || I==Forge){Equipped=true;Gear=I==Forge?Blade:I==MaulPlan?Hammer:Volley;}
    HandId=-1;
    if(I==StaffPlan){Equipped=true;Gear=Staff;}
    if(I<=BowPlan){Equipped=true;Gear=Blade+I;}
    Character();
    Dirty=true;
    Sound(true,Gold);
}

void AValePawn::Harvest(FIntVector Point,int Id)
{
    using namespace Vale;
    Burst(Point,Id,false);
    int Key=Index(Point.X,Point.Y,Point.Z);
    if(Data->Changes.Contains(Key) && !Data->MovedNatural.Contains(Key))return;
    if(!Survival && Id!=Cedar && Id!=Birch && Id!=Granite && Id!=Slate)return;
    const bool SurfaceOre=Point.Z>=Sea && Data->MovedNatural.Contains(Key) && Data->Discoveries.Num()>0;
    if(Id==Copper && (Point.Z<0 || SurfaceOre)){Data->Metal++;Tell(SurfaceOre?TEXT("+1 relic copper"):TEXT("+1 deep copper"));}
    if(Id==Ruby && (Point.Z<-28 || SurfaceOre)){Data->Gems++;Tell(SurfaceOre?TEXT("+1 relic ruby"):TEXT("+1 deep ruby"));}
    if(Id==Cedar || Id==Birch)Data->Wood++;
    else if(Id==Granite || Id==Slate || Id==Moss || Id==Marble || Id==Copper || Id==Gold || Id==Ruby)Data->Stone++;
    else if(Id==Needles || Id==Honey)Data->Fiber++;
    else return;
    Dirty=true;
}
