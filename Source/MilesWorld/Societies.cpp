#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"

const TCHAR* AValePawn::TownName(int I)
{
    static const TCHAR* Names[]={TEXT("Ember Forge"),TEXT("Tidehaven"),TEXT("Rootstone"),TEXT("Cloudspire")};
    return Names[I];
}
const TCHAR* AValePawn::Career(int Id)
{
    static const TCHAR* Work[]={TEXT("Smith"),TEXT("Miner"),TEXT("Net maker"),TEXT("Fisher"),TEXT("Mason"),TEXT("Forester"),TEXT("Scout"),TEXT("Mill keeper")};
    return Work[Id];
}
const TCHAR* AValePawn::Duty(int Id)
{
    static const TCHAR* Jobs[]={TEXT("Smelting copper"),TEXT("Digging ore"),TEXT("Weaving fiber"),TEXT("Hauling reeds"),TEXT("Fitting timber"),TEXT("Cutting logs"),TEXT("Sorting rubies"),TEXT("Crushing geodes")};
    return Jobs[Id];
}
const TCHAR* AValePawn::Harvest(int I)
{
    static const TCHAR* Goods[]={TEXT("ore"),TEXT("reeds"),TEXT("logs"),TEXT("geodes")};
    return Goods[I];
}
const TCHAR* AValePawn::Citizen(int I)
{
    static const TCHAR* Names[]={TEXT("Ash"),TEXT("Flint"),TEXT("Reef"),TEXT("Pearl"),TEXT("Fern"),TEXT("Grove"),TEXT("Zephyr"),TEXT("Gale")};
    return Names[I];
}
const TCHAR* AValePawn::Offer(int I)
{
    static const TCHAR* Deals[]={TEXT("4 wood for 1 copper"),TEXT("2 stone for 3 fiber"),TEXT("3 fiber for 2 wood"),TEXT("5 shards for 1 ruby")};
    return Deals[I];
}
bool AValePawn::CanScout(int I) const
{
    return !Visiting && SiegeId<0 && I>=0 && I<4 && Data->Towns.IsValidIndex(I)
        && Living[I] && Data->Favor.IsValidIndex(I) && Data->Favor[I]>0;
}

void AValePawn::TrackScout(int I)
{
    if(Visiting || SiegeId>=0)return;
    if(Data->ScoutTown==I)Data->ScoutTown=-1;
    else if(CanScout(I))Data->ScoutTown=I;
    else{
        SaveIssue=Living[I]?FString(TEXT("Trade first   /   "))+Offer(I):TEXT("This village is deserted");
        return;
    }
    Dirty=true;
    SaveIssue=Data->ScoutTown<0?TEXT("Scout reports off"):FString(TEXT("Following "))+TownName(I)+TEXT(" in Survive");
}

void AValePawn::Trade(int I)
{
    int* Cost[]={&Data->Wood,&Data->Stone,&Data->Fiber,&Data->Shards};
    int* Gain[]={&Data->Metal,&Data->Fiber,&Data->Wood,&Data->Gems};
    int Prices[]={4,2,3,5},Amounts[]={1,3,2,1};
    if(*Cost[I]<Prices[I]){SaveIssue=TEXT("Gather more materials first");return;}
    if(!Data->Supplies[I]){SaveIssue=TEXT("More stock is coming soon");return;}
    *Cost[I]-=Prices[I];*Gain[I]+=Amounts[I];
    Data->Supplies[I]--;Data->Favor[I]++;
    Speak(Neighbor,6);SaveIssue=TEXT("Trade complete!");Dirty=true;
    if(Data->Favor[I]==1 && CanScout(I)){
        if(Survival && !CanScout(Data->ScoutTown)){
            Data->ScoutTown=I;
            SaveIssue=FString(TownName(I))+TEXT(" scouts will guide you. Change in Villages.");
        }else SaveIssue=TEXT("Scouts unlocked! Select their report in Villages.");
    }
}

bool AValePawn::Occupied(FBox Box,int Skip) const
{
    for(int I=0;I<Residents.Num();I++)if(I!=Skip && Residents[I].Active)
    {
        FVector P=Residents[I].Feet;
        if(Box.Intersect(FBox(P-FVector(.37,.37,0),P+FVector(.37,.37,2))))return true;
    }
    return false;
}

void AValePawn::Settle()
{
    using namespace Vale;
    FRandomStream R(WorldSeed+383);
    Data->Inputs.SetNumZeroed(4);
    Data->ShiftTime.SetNumZeroed(4);
    Residents.SetNum(8);
    if(Data->Towns.Num()!=4)
    {
        Data->Towns.Reset();
        for(int I=0;I<4;I++)
        {
            FIntVector Best;
            int Low=MAX_int32;
            for(int J=0;J<250;J++)
            {
                int A=R.RandRange(135,405)*(I<2?1:-1),B=R.RandRange(-96,96);
                int X=37+(I%2?B:A),Y=64+(I%2?A:B);
                bool Clear=FVector::Dist2D(Data->Feet,FVector(X,Y,0))>21;
                for(auto& Entry:Data->Changes){
                    int P=(Entry.Key%(Size*Size)+Size*Size)%(Size*Size);
                    if(FMath::Abs(P%Size-Origin-X)<=12 && FMath::Abs(P/Size-Origin-Y)<=12){Clear=false;break;}
                }
                if(!Clear)continue;
                int Min=63,Max=0;
                for(int U=-10;U<=10;U+=5)for(int V=-10;V<=10;V+=5){
                    int Z=50;
                    while(Z>2){
                        int Id=At({X+U,Y+V,Z});
                        if(Id && Id!=Needles && Id!=Cedar && Id!=Birch && Id!=Honey)break;
                        Z--;
                    }
                    Min=FMath::Min(Z,Min);Max=FMath::Max(Z,Max);
                }
                int Score=Max-Min+(Min<=Sea?10:0);
                if(Score<Low){Best={X,Y,FMath::Clamp((Max+Min)/2+1,Sea+2,50)};Low=Score;}
                if(Low<=2)break;
            }
            if(Low==MAX_int32){Data->Towns.Reset();return;}
            Data->Towns.Add(Best);
        }
        Dirty=true;
    }
    Data->Stages.SetNumZeroed(4);Data->Favor.SetNumZeroed(4);Data->VillageTime.SetNumZeroed(4);
    if(Data->Supplies.Num()!=4)Data->Supplies.Init(4,4);
    Data->Built.SetNumZeroed(4);
    for(int I=0;I<4;I++)BuildTown(I);
    Data->TownEdition=1;
}

void AValePawn::BuildTown(int Town)
{
    using namespace Vale;
    FIntVector O=Data->Towns[Town];
    FRandomStream Style(WorldSeed*17+Town*613+8203);
    int Roof[]={Coral,Ocean,Mint,Plum},Stone[]={Brick,Frost,Moss,Marble};
    int Paving[]={Slate,Boards,Moss,Marble},Garden[]={Clay,Sand,Meadow,Snow};
    int Inlay[]={Gold,Frost,Boards,Plum};
    int Rhythm=Style.RandRange(3,6);

    auto Put=[&](int X,int Y,int Z,int B){
        FIntVector P=O+FIntVector(X,Y,Z);
        if(In(P))Cells[Index(P.X,P.Y,P.Z)]=B;
    };
    {
        for(int X=-11;X<=11;X++)for(int Y=-11;Y<=11;Y++){
            Trees.Remove({O.X+X,O.Y+Y});
            for(int Z=0;Z+O.Z<Height;Z++)Put(X,Y,Z,Air);
            for(int Z=-2;Z+O.Z>0;Z--){
                if(At(O+FIntVector(X,Y,Z)) && At(O+FIntVector(X,Y,Z))!=Water)break;
                Put(X,Y,Z,Granite);
            }
            bool Street=FMath::Abs(X)<2||FMath::Abs(Y)<2;
            int Paver=Street?Paving[Town]:Garden[Town];
            if(Street && (X+Y)%Rhythm==0 && (FMath::Abs(Y)==1||FMath::Abs(X)==1))Paver=Inlay[Town];
            if(Town==1 && FMath::Abs(Y)==2 && X<3)Paver=Water;
            Put(X,Y,-1,Paver);
        }
        for(int D:{-1,1}){
            for(int Z=0;Z<5;Z++)Put(0,D*5,Z,Town==3?Marble:Town==1?Birch:Cedar);
            Put(0,D*5,5,Lantern);
            for(int Z=2;Z<5;Z++)Put(0,D*6,Z,Roof[Town]);
            Put(0,D*6,3,Stone[Town]);
        }
    }
    auto& Plan=PlansByTown[Town];
    TSet<int> Used;
    for(int H=0;H<3;H++){
        int X=H?-4:7,Y=H?(H==1?-7:7):0;
        int Wide=H?3:5,Deep=H?4:3;
        int Flip=Style.RandRange(0,1)?1:-1;
        int Rise=Style.RandRange(0,1),Pattern=Style.RandRange(0,2);
        int High=(H?4:6)+Rise;
        int Accent=Style.RandRange(0,1)?Inlay[Town]:Roof[Town];
        int First=Plan.Num();
        auto Add=[&](int U,int V,int Z,int B){
            FIntVector P=O+FIntVector(X+U,Y+V*Flip,Z);
            if(!In(P))return;
            int Key=Index(P.X,P.Y,P.Z);
            if(Used.Contains(Key))return;
            Used.Add(Key);Plan.Emplace(P,B);
        };
        // Keep the central aisle and front door clear in every variation.
        for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++){
            int Floor=Boards;
            if(Town==0)Floor=FMath::Abs(V)==2?Brick:(U+V+Pattern)%4?Slate:Granite;
            if(Town==1)Floor=V==0?Ocean:FMath::Abs(V)==1?Frost:Boards;
            if(Town==2)Floor=FMath::Abs(V)<=1?Boards:(U+V+Pattern)%3?Meadow:Moss;
            if(Town==3)Floor=FMath::Abs(U)+FMath::Abs(V)==2+Pattern?Gold:(U==0||V==0?Plum:Marble);
            Put(X+U,Y+Flip*V,-1,Floor);
        }
        auto Rim=[&](int U,int V){return FMath::Abs(U)==Deep||FMath::Abs(V)==Wide;};
        auto Gate=[&](int U,int V,int Z){return U==-Deep && FMath::Abs(V)<=1 && Z<4;};
        if(Town==0){
            // Masonry stronghold, recessed crucible, copper stock and paired stacks.
            for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++)if(Rim(U,V)){
                bool Support=(FMath::Abs(U)==Deep && (FMath::Abs(V)==2||FMath::Abs(V)==Wide))||
                             (FMath::Abs(V)==Wide && U==Pattern-1);
                for(int Z=0;Z<High;Z++){
                    if(Gate(U,V,Z))continue;
                    if(!Support && (Z==2 || Z==3) && (U+V+Pattern)%2==0)continue;
                    Add(U,V,Z,Support?Slate:(Z==0?Granite:Z==High-1?Accent:Brick));
                }
                if((U+V+Pattern)%2==0)Add(U,V,High+1,Brick);
            }
            for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++)
                Add(U,V,High,FMath::Abs(V)==1?Copper:Slate);
            int Stacks=H?1:2;
            for(int J=0;J<Stacks;J++){
                int V=J?Wide-1:1-Wide;
                int Peak=High+3+Style.RandRange(0,2);
                for(int Z=0;Z<=Peak;Z++)Add(Deep-1,V,Z,Z==Peak?Lantern:Z%3?Brick:Coal);
            }
            for(int V=-1;V<=1;V++)for(int Z=0;Z<=4;Z++)
                Add(Deep-1,V,Z,Z==1||Z==2?(V?Coal:Lantern):Z==4?Copper:Brick);
            Add(0,2,0,Coal);Add(0,2,1,Slate);Add(1,2,1,Slate);
            Add(-1,-2,0,Table);Add(0,-2,0,Copper);Add(-1,-2,1,Gold);
            for(int D:{-1,1}){
                Add(-Deep-1,D*2,2,Lantern);
                Add(-Deep-1,D*2,3,Copper);
                Add(-Deep-1,D*2,0,Brick);
                Add(-Deep-1,D*2,1,Slate);
            }
            Add(-Deep-1,0,4,Lantern);
        }else if(Town==1){
            // Open trading pier. Curved eaves rise at both tips like a boat.
            for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++)if(Rim(U,V)){
                bool Post=FMath::Abs(U)==Deep?(FMath::Abs(V)==Wide||FMath::Abs(V)==2):U==0;
                if(Post)for(int Z=0;Z<High;Z++)Add(U,V,Z,Z==1||Z==High-2?Ocean:Birch);
                else if(U!=-Deep)Add(U,V,0,Boards);
                if(!Gate(U,V,High-1))Add(U,V,High-1,Ocean);
            }
            for(int U=-Deep-1;U<=Deep+1;U++)for(int V=-Wide-1;V<=Wide+1;V++){
                int Edge=FMath::Abs(V);
                int Z=High+(Wide-Edge+1)/2+(Edge==Wide+1)+(FMath::Abs(U)==Deep+1 && Edge>=Wide);
                Add(U,V,Z,Edge==Wide+1?Frost:(U+Pattern)%3==0?Marble:Ocean);
                if(Edge==Wide+1)Add(U,V,Z-1,Ocean);
            }
            for(int U=-Deep+1;U<Deep;U++){
                Add(U,Wide-1,0,(U+Pattern)%3?Table:Chest);
                if(U%2==0)Add(U,Wide-1,1,U==0?Coral:Frost);
            }
            for(int D:{-1,1}){
                Add(-Deep,D*2,High-2,Lantern);
                Add(-Deep-1,D*2,High-2,Lantern);
                Add(Deep-1,D,0,Boards);Add(Deep-1,D,1,Chair);
            }
            Add(Deep,0,1,Ocean);Add(Deep,0,2,Frost);Add(Deep,0,3,Ocean);
            Add(0,-2,0,Table);Add(0,-2,1,Lantern);
            if(!H)for(int U=-2;U<=2;U++)Put(X+U,Y-3*Flip,-1,Water);
        }else if(Town==2){
            // A stone garden lodge. The roof steps inward in planted terraces.
            High-=1;
            for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++)if(Rim(U,V)){
                bool Corner=FMath::Abs(U)==Deep && FMath::Abs(V)==Wide;
                for(int Z=0;Z<High;Z++){
                    if(Gate(U,V,Z))continue;
                    if(!Corner && Z==2 && FMath::Abs(V)>2 && U%2==0)continue;
                    Add(U,V,Z,Corner?Cedar:Z==High-1?Boards:(U+V+Pattern)%3?Moss:Granite);
                }
            }
            for(int U=-Deep-1;U<=Deep+1;U++)for(int V=-Wide-1;V<=Wide+1;V++){
                int Ring=FMath::Min(Deep+1-FMath::Abs(U),Wide+1-FMath::Abs(V));
                int Z=High+FMath::Min(3,Ring);
                Add(U,V,Z,Ring?Meadow:Needles);
                if(Ring)Add(U,V,Z-1,Moss);
                if(Ring==1 && (U+V+Pattern)%4==0)Add(U,V,Z+1,Honey);
            }
            int TreeX=Pattern-1;
            for(int Z=High+3;Z<=High+5;Z++)Add(TreeX,0,Z,Cedar);
            for(int U=-1;U<=1;U++)for(int V=-1;V<=1;V++)Add(TreeX+U,V,High+6,Pattern==2?Honey:Needles);
            Add(TreeX,0,High+7,Needles);
            for(int U=-Deep+1;U<Deep;U++){
                Add(U,Wide-1,0,Loam);Add(U,Wide-1,1,(U+Pattern)%3?Needles:Honey);
            }
            for(int V=-1;V<=1;V++){Add(Deep-1,V,0,Shelf);Add(Deep-1,V,1,Shelf);}
            for(int D:{-1,1}){
                Add(-Deep-1,D*2,0,Moss);Add(-Deep-1,D*2,1,Lantern);
                Add(-Deep-1,D*2,2,Needles);
            }
            Add(-1,-2,0,Table);Add(-1,-2,1,Lantern);Add(0,-2,0,Chair);
        }else{
            // A wind observatory with freestanding arches and a stepped spire.
            for(int D:{-1,1})for(int V:{-Wide,-2,2,Wide}){
                for(int Z=0;Z<High;Z++)Add(D*Deep,V,Z,Z==0||Z==High-1?Gold:Marble);
                Add(D*Deep,V-(V>0?1:-1),High-2,Plum);
            }
            for(int D:{-1,1}){
                for(int Z=0;Z<High;Z++)Add(0,D*Wide,Z,Z==High-2?Lantern:Marble);
                for(int U=-Deep;U<=Deep;U++)Add(U,D*Wide,High-1,Plum);
                for(int V=-Wide;V<=Wide;V++)Add(D*Deep,V,High-1,Marble);
                for(int J=0;J<3+Pattern;J++)Add(-Deep-1,D*Wide,High-1-J,J==2?Gold:Plum);
                Add(0,D*2,0,Chair);
            }
            for(int U=-Deep;U<=Deep;U++)for(int V=-Wide;V<=Wide;V++)
                if(Rim(U,V))Add(U,V,High,Accent);
            for(int R=3;R>=0;R--)for(int U=-R;U<=R;U++)for(int V=-R;V<=R;V++)
                if(FMath::Max(FMath::Abs(U),FMath::Abs(V))==R)Add(U,V,High+3-R,R%2?Plum:Marble);
            Add(0,0,High+4,Gold);Add(0,0,High+5,Lantern);
            for(int Z=0;Z<=4;Z++)Add(Deep-1,0,Z,Z==2?Lantern:Gold);
            for(int D:{-1,1}){
                Add(Deep-1,D,2,Frost);Add(Deep-1,D*2,2,Plum);
                Add(Deep-1,D,3,Gold);Add(Deep-1,D,1,Gold);
            }
            Add(-1,Wide-1,0,Shelf);Add(-1,Wide-1,1,Shelf);
        }
        if(H){
            Add(-Deep+1,-Wide+1,0,Bed);Add(-Deep+2,-Wide+1,0,BedEnd);
        }

        // Foundation first, then frame, lintels and the stepped gables.
        for(int A=First+1;A<Plan.Num();A++){
            int K=A;
            while(K>First && Plan[K-1].Key.Z>Plan[K].Key.Z){Plan.Swap(K-1,K);K--;}
        }
        Ends[Town][H]=Plan.Num();
    }
    if(!Data->TownEdition && Data->Built[Town]>0){
        // Translate the old identical plans by completed buildings and progress within each.
        int Old[]={0,386,626,866};
        int Done=FMath::Clamp(Data->Stages[Town],0,3);
        int Base=Done?Ends[Town][Done-1]:0;
        if(Done<3)Base+=FMath::Clamp(Data->Built[Town]-Old[Done],0,Old[Done+1]-Old[Done])*(Ends[Town][Done]-Base)/(Old[Done+1]-Old[Done]);
        Data->Built[Town]=Base;Dirty=true;
    }
    // Retain the paved footprint and lamp posts separately. Never change the
    // indices in the construction plan, which are persisted in existing worlds.
    auto& BasePlan=TownBase[Town];
    BasePlan.Reset();
    for(int Z=-1;Z<=5;Z++)for(int X=-11;X<=11;X++)for(int Y=-11;Y<=11;Y++){
        FIntVector P=O+FIntVector(X,Y,Z);
        if(!In(P) || Used.Contains(Index(P.X,P.Y,P.Z)))continue;
        int B=Cells[Index(P.X,P.Y,P.Z)];
        if(B && B!=Water)BasePlan.Emplace(P,B);
    }
    Data->Built[Town]=FMath::Clamp(Data->Built[Town],0,Plan.Num());
    Data->Stages[Town]=0;
    for(int End:Ends[Town])Data->Stages[Town]+=End<=Data->Built[Town];
    for(int J=0;J<Data->Built[Town];J++){
        auto P=Plan[J].Key;
        int Key=Index(P.X,P.Y,P.Z);
        if(!Data->Rubble.Contains(Key))Cells[Key]=Plan[J].Value;
    }
}

// A surviving crew can rebuild even below the threshold for sending patrols.
// Recheck original sites so damage from old saves and later raids is recoverable.
void AValePawn::RepairTown(int Town,float Dt)
{
    using namespace Vale;
    if(Visiting || !Data->Population.IsValidIndex(Town) || !Data->Population[Town] || RaidTarget==Town)return;
    if((RepairTime[Town]-=Dt)>0)return;
    RepairTime[Town]=.9f;
    auto Restore=[&](const TPair<FIntVector,int>& Entry){
        auto P=Entry.Key;
        int Key=Index(P.X,P.Y,P.Z);
        if(At(P) || Data->RestoreIn.Contains(P) || InFlight(P) || CamperAt(P))return false;
        FBox Zone(FVector(P)+FVector(.001),FVector(P)+FVector(.999));
        if(Occupied(Zone) || Touching(Zone)>=0 || Zone.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8))))return false;
        // Restore village ownership. Air edits would otherwise undo repairs on load.
        SetCell(P,Entry.Value);
        Data->Changes.Remove(Key);
        Data->Rubble.Remove(Key);
        RefreshColumn(P);
        if(FVector::DistSquared(Data->Feet,FVector(P))<18*18)Burst(P,Entry.Value,true);
        return true;
    };
    for(const auto& Entry:TownBase[Town])if(Restore(Entry))return;
    for(int J=0;J<Data->Built[Town];J++)if(Restore(PlansByTown[Town][J]))return;
}

void AValePawn::Construction(int Town,float Dt)
{
    using namespace Vale;
    auto& Plan=PlansByTown[Town];
    int& CursorBlock=Data->Built[Town];
    BuilderTime[Town]-=Dt;
    if(BuilderTime[Town]>0 || CursorBlock>=Plan.Num())return;
    BuilderTime[Town]=.18f;
    TSet<int> Updated;
    for(int N=0;N<3 && CursorBlock<Plan.Num();N++){
        auto Entry=Plan[CursorBlock];
        auto P=Entry.Key;
        int Key=Index(P.X,P.Y,P.Z);
        FBox Box(FVector(P)+FVector(.001),FVector(P)+FVector(.999));
        if(CamperAt(P)||Occupied(Box)||Box.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8)))||Touching(Box)>=0 || InFlight(P))break;
        CursorBlock++;Dirty=true;
        for(int J=0;J<3;J++)if(CursorBlock==Ends[Town][J])Data->Stages[Town]=J+1;
        if(Data->Changes.Contains(Key)||At(P)){
            Data->Rubble.Add(Key);
            continue;
        }
        Cells[Key]=Entry.Value;Disturb(P);
        if(Entry.Value==Lantern)Lamps.Add(P);
        for(int Y=(P.Y+Origin-1)/Chunk;Y<=(P.Y+Origin+1)/Chunk;Y++)
        for(int X=(P.X+Origin-1)/Chunk;X<=(P.X+Origin+1)/Chunk;X++)Updated.Add(X+Across*Y);
        if(!N && FVector::Dist(FVector(P),Data->Feet)<15 && CursorBlock%12==1)Burst(P,Entry.Value,true);
    }
    for(int I:Updated)if(Detail[I]==2)Rebuild(I%Across,I/Across);
}


void AValePawn::VisitTown(int Town)
{
    if(SiegeId>=0)return;
    if(!Data->Towns.IsValidIndex(Town))return;
    if(Survival && !Friendly(Town)){
        const FVector Center=FVector(Data->Towns[Town])+FVector(.5,.5,0);
        double BestScore=1.e9;
        FVector Arrival=Center;
        for(int Radius:{26,29,32,36})for(int N=0;N<32;N++){
            FVector Point=Center+FRotator(0,180+N*11.25,0).Vector()*Radius;
            Point.X=FMath::FloorToDouble(Point.X)+.5;
            Point.Y=FMath::FloorToDouble(Point.Y)+.5;
            if(!FindGround(Point))continue;
            Point.Z+=.001;
            if(Overlap(Point) || Touching(FBox(Point-FVector(.3,.3,0),Point+FVector(.3,.3,1.8)))>=0)continue;
            bool Safe=true;
            for(int J=0;J<4;J++)if(!Friendly(J)){
                if(RouteType[J]){
                    FVector Along=PatrolEnd[J]-PatrolSite[J];Along.Z=0;
                    double Progress=FMath::Clamp(FVector::DotProduct(Point-PatrolSite[J],Along)/FMath::Max(1.,Along.SizeSquared()),0.,1.);
                    if(FVector::Dist2D(Point,PatrolSite[J]+Progress*Along)<21)Safe=false;
                }
                if(FVector::Dist2D(Point,FVector(Data->Towns[J]))<24 ||
                    (RouteType[J] && FVector::Dist2D(Point,PatrolSite[J])<21))Safe=false;
            }
            for(int J=53;J<Herd.Num() && J<85;J++)
                if(Herd[J].Pos.Z>=0 && Herd[J].Variant==200 && FVector::Dist(Point,Herd[J].Pos)<21)Safe=false;
            if(!Safe)continue;
            FVector Impact;
            double Score=Radius+FMath::Abs(Point.Z-Center.Z)*1.4;
            // Hunters may follow prey away from their route.
            for(int J=0;J<38 && J<Herd.Num();J++)
                if(Herd[J].Pos.Z>=0 && FVector::Dist2D(Center,Herd[J].Pos)<16 &&
                   FVector::Dist2D(Point,Herd[J].Pos)<21)Score+=9;
            if(Strike(Point+FVector(0,0,1.6),Center+FVector(0,0,5),0,Impact,0,true))Score+=18;
            FVector Last=Point;
            for(int K=1;K<=14;K++){
                FVector StepPoint=Point+(Center-Point).GetSafeNormal2D()*K;
                if(!FindGround(StepPoint)){Score+=6;continue;}
                if(FMath::Abs(StepPoint.Z-Last.Z)>1.1)Score+=5;
                Last=StepPoint;
            }
            if(Score<BestScore){BestScore=Score;Arrival=Point;}
        }
        if(BestScore>=1.e9){SaveIssue=TEXT("No safe approach. Try again when the patrol moves.");return;}
        Data->Feet=Arrival;Data->Look=(Center-Arrival).Rotation();Speed=FVector::ZeroVector;
        Grace=5;Dirty=true;Open(0);Stream(true);
        Tell(FString::Printf(TEXT("%s ahead    /    %d blocks"),TownName(Town),FMath::RoundToInt32(FVector::Dist2D(Center,Arrival))),4);
        return;
    }
    for(int X=-5;X>=-10;X--)for(int Y=-1;Y<=1;Y++){
        FVector Spot=FVector(Data->Towns[Town])+FVector(X+.5,Y+.5,.001);
        if(Overlap(Spot)||!At(Data->Towns[Town]+FIntVector(X,Y,-1)))continue;
        Data->Feet=Spot;Data->Look=FRotator(-3,0,0);Speed=FVector::ZeroVector;
        Grace=5;Dirty=true;Open(0);Stream(true);Tell(TownName(Town));return;
    }
    SaveIssue=TEXT("The path is blocked");
}

void AValePawn::VillageTick(float Dt)
{
    using namespace Vale;
    if(Menu || Dt<=0)return;
    if(!Visiting)Relations(Dt);
    Neighbor=-1;double Range=4.2;
    Caption-=Dt;if(Caption<=0)Exchange.Empty();
    for(int I=0;I<Data->Towns.Num();I++){
        FVector O=FVector(Data->Towns[I])+FVector(.5,.5,.001);
        bool Near=FVector::Dist(O,ClosestScout(O))<48;
        float& Time=Data->VillageTime[I];
        if(!Visiting){
        float Last=Time;
        if(Near)Time+=Dt;
        if(Living[I] && (Near || Time>0 || Data->Season>240))Construction(I,Dt);
        if(Data->Built[I]>0 || Near)RepairTown(I,Dt);
        if(Near && Data->Built[I]<PlansByTown[I].Num() && int(Last*2)!=int(Time*2)){
            auto NextPiece=PlansByTown[I][Data->Built[I]];
            if(FVector::Dist(FVector(NextPiece.Key),Data->Feet)<18){
                auto& Builder=Residents[2*I];
                if(Builder.Active){
                    FVector Start=Builder.Feet+FVector(0,0,1.17);
                    FVector End=FVector(NextPiece.Key)+FVector(.5);
                    Burst(NextPiece.Key,NextPiece.Value,true);
                    for(int Dust=0;Dust<4;Dust++){
                        FVector P=FMath::Lerp(Start,End,.12*Dust);
                        Fragments[(Cursor-4+Dust)%36]=Chip{P*100,(End-P)*320+FVector(0,0,165),.31f};
                    }
                }
            }
        }
        // Keep distant production running without requiring rendered workers.
        if(Living[I] && (Near || Time>0 || Data->Stages[I]>0)){
            float& Shift=Data->ShiftTime[I];
            int& Stock=Data->Supplies[I];
            int& Raw=Data->Inputs[I];
            float Before=Shift;
            Shift+=Dt;
            int Hands=FMath::Max(0,Data->Population[I]-4);
            if(Before<10 && Shift>=10 && (Present(2*I+1) || Hands>0)){
                Raw=FMath::Min(8,Raw+1+Hands/3);Dirty=true;
                if(Near && Residents[I*2+1].Active)Burst(FIntVector(Residents[I*2+1].Feet),I==0?Granite:I==1?Needles:I==2?Cedar:Plum,true);
            }
            if(Shift>=18){
                Shift-=18;
                int Other=(I+1)%4;
                if(Stock>3 && Living[Other] && Data->Supplies[Other]<4){Stock--;Data->Supplies[Other]++;}
                int Output=(!Present(2*I) && !Hands)?0:FMath::Min3(Raw,1+Hands/3,FMath::Max(0,6-Stock));
                Stock+=Output;Raw-=Output;Dirty=true;
                if(Output && Near && Residents[I*2].Active)Burst(FIntVector(Residents[I*2].Feet),I==0?Copper:I==1?Mint:I==2?Boards:Ruby,true);
            }
        }
        }
        for(int D=0;D<2;D++){
            int Id=2*I+D;
            auto& R=Residents[Id];
            while(People.Num()<=Id){
                auto* Part=NewObject<UProceduralMeshComponent>(this);
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);Part->RegisterComponent();
                People.Add(Part);
                FColor Hues[]={FColor(219,39,9,30),FColor(8,89,204,30),FColor(33,131,47,30),FColor(133,53,203,30)};
                FColor Cloak=Hues[I],Trim(254,171,28,49),Ink(14,9,24,22),Skin=D?FColor(126,52,25,25):FColor(234,133,70,26);
                Mesh M;
                for(int A:{-1,1}){
                    M.Box({0.,A*14.,22.},{13,11,22},Ink);
                    M.Box({0.,A*29.,87.},{11,8,27},Cloak);
                    M.Box({2.,A*29.,60.},{10,8,9},Skin);
                }
                M.Box({0,0,76},{18,24,39},Cloak);M.Box({0,0,65},{19,25,5},Trim);
                M.Box({0,0,140},{24,25,25},Skin);M.Box({-16,0,144},{11,27,25},Ink);
                for(int A:{-1,1})M.Box({25.,A*12.,142.},{2,4,5},Ink);
                M.Box({0,0,166},{29,31,6},D?Ink:Cloak);
                M.Box({0,0,178},{21,22,7},Cloak);M.Box({22,0,178},{3,6,6},Trim);
                M.Box({19,0,103},{3,19,4},Trim);
                M.Box({23,0,92},{4,7,7},Ink);
                M.Box({27,0,92},{2,4,4},Trim);
                M.Box({25,0,126},{2,6,2},Ink);
                for(int A:{-1,1}){
                    M.Box({27.,A*11.,144.},{1,2,2},FColor(244,233,212,38));
                    M.Box({23.,A*12.,152.},{3,7,2},Ink);
                    M.Box({0.,A*29.,72.},{12,8,3},Trim);
                    M.Box({6.,A*14.,9.},{15,12,8},FColor(55,23,8,19));
                    if(I==0)M.Box({0.,A*23.,182.},{8,5,10},Trim);
                    if(I==1)M.Box({0.,A*28.,160.},{15,6,4},FColor(95,202,224,47));
                    if(I==2)M.Box({0.,A*23.,183.},{12,7,4},FColor(60,161,25,21));
                    if(I==3)M.Box({0.,A*25.,182.},{5,5,13},FColor(193,171,254,62));
                }
                if(!D)M.Box({-6,0,190},{11,12,6},Trim);
                // Backpacks for field workers, aprons for workshop staff.
                if(D){
                    M.Box({-24,0,85},{7,19,22},FColor(93,45,21,25));
                    for(int J:{-1,1})M.Box({-29.,J*12.,88.},{4,3,24},Trim);
                }else{
                    M.Box({20,0,79},{2,16,20},FColor(71,33,15,20));
                    M.Box({22,0,72},{2,12,5},Trim);
                }
                Rig(Id+1,Part,M);
            }
            auto* Part=People[Id].Get();
            if(Visiting){
                Part->SetVisibility(R.Active,true);
                if(R.Active){
                    Part->SetWorldLocationAndRotation(R.Feet*100,FRotator(0,R.Yaw,0));
                    PoseWalker(Id+1,R.Stride,.65f,0);
                }
                continue;
            }
            if(!Near || !Living[I] || !Present(Id)){Part->SetVisibility(false,true);R.Active=false;continue;}
            float Cycle=FMath::Fmod(Time,30.f);
            FVector Meeting=O+FVector(0,D?1.35:-1.35,0);
            FVector Goal=Meeting;
            bool Building=Data->Built[I]<PlansByTown[I].Num();
            FVector Job=Building?FVector(PlansByTown[I][Data->Built[I]].Key)+FVector(.5,.5,0):O;
            if(Cycle>9 && Cycle<25){
                if(Building && !D)Goal+=FVector(Data->Stages[I]==0?2:-2,(D?1:-1)*FMath::Min(2.,FMath::Abs(Job.Y-O.Y)),0);
                else Goal+=FVector(D?-4:2,D?1:-1,0);
            }
            auto CanStand=[&](FVector P){
                FBox Box(P-FVector(.38,.38,0),P+FVector(.38,.38,2));
                int B=At({FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),int(P.Z)-1});
                return B && B!=Water && !Blocked(Box) && !Occupied(Box,Id) && Touching(Box)<0 &&
                    !Box.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8)));
            };
            if(!R.Active || !CanStand(R.Feet)){
                R.Active=false;
                for(int J=0;J<9;J++){
                    FVector Try=Meeting+FVector(J%2?J/2+1:-J/2,0,0);
                    if(CanStand(Try)){R.Feet=Try;R.Active=true;break;}
                }
            }
            Part->SetVisibility(R.Active,true);
            if(!R.Active)continue;
            FVector Next=FMath::VInterpConstantTo(R.Feet,Goal,Dt,1.55f);
            FVector Delta=Next-R.Feet;
            bool Moving=!Delta.IsNearlyZero() && CanStand(Next);
            if(Moving){R.Feet=Next;R.Stride+=Dt*11;}
            double Dist=FVector::Dist(R.Feet,Data->Feet);
            if(Dist<Range){Range=Dist;Neighbor=Id;}
            R.Yaw=(Dist<3?Data->Feet-R.Feet:Moving?Delta:Building && Cycle>9?Job-R.Feet:O-R.Feet).Rotation().Yaw;
            Part->SetWorldLocationAndRotation(R.Feet*100+FVector(0,0,Moving?FMath::Abs(FMath::Sin(R.Stride))*5:0),FRotator(0,R.Yaw,0));
            PoseWalker(Id+1,R.Stride,Moving?.72f:0.f,Cycle>9 && Cycle<25 && !Moving?.55f+.43f*FMath::Sin(Time*12):0.f);
            float Cue=D?5.f:1.f;
            if(Present(Id^1) && Dist<20 && Cycle>=Cue && Cycle-Dt<Cue){
                static const TCHAR* Lines[]={TEXT("Forge lit. Is the iron ready?"),TEXT("Ready! Two strikes, then cool it."),TEXT("The tide is rising. Are the boats safe?"),TEXT("Safe in the cove. The nets are full."),TEXT("Stone by stone. Is the foundation level?"),TEXT("Level and firm. Plant the roots!"),TEXT("West wind! Shall we raise the sails?"),TEXT("Raise them high! Catch the wind!")};
                static const TCHAR* More[4][10]={
                    {TEXT("Did you hear that ring?"),TEXT("Twice! The blade is ready."),TEXT("Can we trade for coal?"),TEXT("Ask the miners at Rootstone."),TEXT("Those sparks are flying!"),TEXT("Quick, close the bellows!"),TEXT("Bank the coals tonight."),TEXT("I will take the first watch."),TEXT("Did you bend my tongs?"),TEXT("Only a little!")},
                    {TEXT("Can you see the shoal?"),TEXT("There! Silver fins!"),TEXT("Who tied that knot?"),TEXT("Me. Is it holding?"),TEXT("Watch out! A wave!"),TEXT("Grab the rope!"),TEXT("Keep a lamp by the dock."),TEXT("I will guide the boats in."),TEXT("Another hole in the net?"),TEXT("That crab is clever!")},
                    {TEXT("Did the seedlings take?"),TEXT("All of them, even the oak!"),TEXT("Is the stone dry yet?"),TEXT("Give it another hour."),TEXT("Look! Fresh tracks!"),TEXT("A stag was here."),TEXT("Seal the garden gate."),TEXT("I can hear them outside."),TEXT("Is that my shovel?"),TEXT("I knew I forgot something!")},
                    {TEXT("Can you see the valley?"),TEXT("All the way to the river!"),TEXT("How fast are the sails?"),TEXT("Two turns a breath."),TEXT("There goes my kite!"),TEXT("I have the string!"),TEXT("Bring the sails in."),TEXT("The night wind is turning."),TEXT("Where did my hat go?"),TEXT("Ask the owl!")}};
                int CycleId=int(Time/30)+WorldSeed%5;
                int Topic=Night() && CycleId%2==0?3:CycleId%6;
                const TCHAR* Words=Topic==5?Lines[Id]:More[I][Topic*2+D];
                if(Data->Season>=480 && !(Data->Treaties&(1<<I)) && CycleId%2==0)
                    Words=Data->Season>=FirstRaid && Survival?(D?TEXT("Ask each village to make peace."):TEXT("The war has reached our gates.")):
                        (D?TEXT("Maybe our visitor can persuade us to make peace."):TEXT("Our neighbors are arguing over the river again."));
                Exchange=FString(Citizen(Id))+TEXT("   /   ")+Words;Caption=3.65f;
                Speak(Id,Topic==5?-1:Topic);
            }
        }
    }
}

void AValePawn::Speak(int Id,int Cue)
{
#if !MILES_SOURCE_EDITION
    if(!Residents.IsValidIndex(Id)||!Present(Id))return;
    if(IsValid(Speech) && Speech->IsPlaying()){
        if(Cue>=5)return;
        Speech->Stop();
    }
    auto& R=Residents[Id];
    FString File=Cue<0?FString::Printf(TEXT("Voices/Clean%d.wav"),Id):FString::Printf(TEXT("Voices/Cue%d_%d.wav"),Id,Cue);
    TArray<uint8> Bytes;
    if(FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/File)) && Bytes.Num()>44){

                    auto* Wave=NewObject<USoundWaveProcedural>();
                    Wave->SetSampleRate(24000);Wave->NumChannels=1;Wave->Duration=(Bytes.Num()-44)/48000.f;
                    Wave->QueueAudio(Bytes.GetData()+44,Bytes.Num()-44);
                    Speech=UGameplayStatics::SpawnSoundAtLocation(this,Wave,R.Feet*100+FVector(0,0,145),FRotator::ZeroRotator,1,1,0,Falloff);
                    if(Test)UE_LOG(LogTemp,Display,TEXT("LIFE speaker=%d cue=%d"),Id,Cue);
    }
#endif
}
