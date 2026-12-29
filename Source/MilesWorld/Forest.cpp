#include "Vale.h"

// Keep existing trunk sites, landmarks, mineral deposits and terrain random
// streams intact. Each tree has a private seed and uses editable voxel cells.
void AValePawn::Forest()
{
    using namespace Vale;
    int Counts[6]={};
    for(auto& Entry:Trees){
        int X=Entry.Key.X,Y=Entry.Key.Y,Root=Entry.Value.X,Old=Entry.Value.Y;
        int Wood=At({X,Y,Root});
        if(Wood!=Cedar && Wood!=Birch)continue;
        bool Snowy=At({X,Y,Root-1})==Snow;
        uint32 Hash=uint32(X)*73856093u ^ uint32(Y)*19349663u ^ uint32(WorldSeed)*83492791u;
        FRandomStream Rand(int32(Hash^(Hash>>16)));
        float Grove=FMath::PerlinNoise2D(FVector2D((X+WorldSeed%239)*.043,(Y-WorldSeed%389)*.043));
        int Form=Snowy?Rand.RandRange(0,1):Rand.RandRange(0,5);
        if(!Snowy && Grove<-.17f && Rand.FRand()<.7f)Form=0;
        if(!Snowy && Grove>.17f && Rand.FRand()<.65f)Form=3;
        Counts[Form]++;
        int Top=FMath::Min(Height-Root-1,Form==0?Rand.RandRange(10,15):Form==1?Rand.RandRange(7,11):
            Form==2?Rand.RandRange(5,7):Form==3?Rand.RandRange(6,9):Form==4?Rand.RandRange(8,12):Rand.RandRange(5,8));
        int Leaves=(Form==3 || (Form==2 && Wood==Birch))?Honey:Needles;
        int Axis=Rand.RandRange(0,3);
        // A conservative two-cell radius keeps the collision and tree-felling bounds identical.
        for(int K=2;K<=Old;K++)for(int A=-2;A<=2;A++)for(int B=-2;B<=2;B++){
            auto& Cell=Cells[Index(X+A,Y+B,Root+K)];
            if(Cell==Honey || Cell==Needles || (A==0 && B==0 && Cell==Wood) ||
               (Snowy && K>=Old-1 && Cell==Snow && At({X+A,Y+B,Root+K-1})!=Loam))Cell=Air;
        }
        auto Leaf=[&](int A,int B,int K){
            if(K<2||K>Top||FMath::Abs(A)>2||FMath::Abs(B)>2)return;
            for(int J=0;J<Axis;J++){int T=A;A=-B;B=T;}
            auto& C=Cells[Index(X+A,Y+B,Root+K)];
            if(!C)C=Snowy && K>=Top-1?Snow:Leaves;
        };
        auto Crown=[&](int K,int Radius,int Offset=0){
            for(int A=-Radius;A<=Radius;A++)for(int B=-Radius;B<=Radius;B++){
                if(Radius>0 && FMath::Abs(A)==Radius && FMath::Abs(B)==Radius && Rand.FRand()<.78f)continue;
                Leaf(A+Offset,B,K);
            }
        };
        for(int K=2;K<=Top-2;K++){
            auto& C=Cells[Index(X,Y,Root+K)];
            if(!C)C=Wood;
        }
        switch(Form){
        case 0: // Tall cedars with separated, tapering skirts.
            for(int K=3;K<Top-1;K++)Crown(K,K>=Top-3?1:(K%3==0?2:K%3==1?1:0));
            Crown(Top-1,1);break;
        case 1: // Narrow alpine spire.
            for(int K=2;K<Top;K++)Crown(K,K<=3?2:K==Top-1?0:1);
            break;
        case 2: // Low, flat umbrella.
            Crown(Top-2,1);Crown(Top-1,2);Crown(Top,2);break;
        case 3: // Asymmetric honey crowns.
            Crown(Top-3,1,-1);Crown(Top-2,2);Crown(Top-1,2);Crown(Top,1,1);break;
        case 4: // Twin lobes and a high central tuft.
            for(int D:{-1,1}){
                Crown(Top-4+D,1,D);Crown(Top-3+D,1,D);
            }
            Crown(Top-1,1);break;
        case 5: // Trailing branches.
            Crown(Top,1);Crown(Top-1,2);Crown(Top-2,2);
            for(int D:{-1,1})for(int A=-1;A<=1;A++){
                int Length=Rand.RandRange(1,3);
                for(int K=0;K<Length;K++){Leaf(A,D*2,Top-3-K);Leaf(D*2,A,Top-3-K);}
            }
            break;
        }
        Leaf(0,0,Top-1);Leaf(0,0,Top);
        Entry.Value.Y=Top;
    }
    if(Test)UE_LOG(LogTemp,Display,TEXT("GROVES %d %d %d %d %d %d hash=%u"),Counts[0],Counts[1],Counts[2],Counts[3],Counts[4],Counts[5],FCrc::MemCrc32(Cells.GetData(),Cells.Num()));
}
