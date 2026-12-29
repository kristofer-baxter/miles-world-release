#include "StrikeMotion.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace CampNet {
constexpr int LanPort=42765, Seats=8;
constexpr uint32 Magic=0x4d57010a;
constexpr uint32 LegacyTags[]={0x4d570106,0x4d570107,0x4d570108,0x4d570109};
// Fixed-width little-endian records. No network strings, file paths or UObject data.
enum Code { Find=1, WorldOffer, Edit, Attack, Switch, Hello, Welcome, Ready, Clock, Player, Cell, Beast, Local, Party, Gone, Hurt, Stock, Make, TrialState, BaseCamp, Fallen, Mend=23, HeartState, ContactCue, TeamRecap, Again, Denied, Aid, AidState, TrapPulse, StaffBeam, ShardLife };
struct Msg {
    int Op,A=0,B=0,C=0,D=0,E=0,F=0,G=0,H=0;
    uint32 Tag=Magic;
    FVector Pos()const{return FVector(A,B,C)*.001;}
    void Locate(FVector V){A=FMath::RoundToInt(V.X*1000);B=FMath::RoundToInt(V.Y*1000);C=FMath::RoundToInt(V.Z*1000);}
};
static_assert(sizeof(Msg)==40);
bool Valid(FVector V){return V.X>=-Vale::Origin && V.X<Vale::Limit && V.Y>=-Vale::Origin && V.Y<Vale::Limit && V.Z>=Vale::Bottom && V.Z<512;}
bool PrivateIP(uint32 IP){return IP>>24==10 || IP>>20==0xac1 || IP>>16==0xc0a8 || IP>>16==0xa9fe;}
struct Net {uint32 IP,Mask;};
TArray<Net> Networks(bool Testing){
    if(Testing)return {{0x7f000001,0xffffffff}};
    TArray<Net> Out;
    ULONG Bytes=16384;
    TArray<uint8> Buffer;
    for(int I=0;I<3;I++){
        Buffer.SetNumUninitialized(Bytes);
        auto* Head=reinterpret_cast<IP_ADAPTER_ADDRESSES*>(Buffer.GetData());
        auto Status=GetAdaptersAddresses(AF_INET,0,nullptr,Head,&Bytes);
        if(Status==ERROR_BUFFER_OVERFLOW)continue;
        if(Status!=0)break;
        for(auto* N=Head;N;N=N->Next){
            if(N->OperStatus!=IfOperStatusUp || (N->IfType!=IF_TYPE_ETHERNET_CSMACD && N->IfType!=IF_TYPE_IEEE80211))continue;
            for(auto* U=N->FirstUnicastAddress;U;U=U->Next){
                if(U->OnLinkPrefixLength<8 || U->OnLinkPrefixLength>30)continue;
                uint32 IP=ntohl(reinterpret_cast<sockaddr_in*>(U->Address.lpSockaddr)->sin_addr.s_addr);
                if(PrivateIP(IP))Out.Add(Net{IP,0xffffffffu<<(32-U->OnLinkPrefixLength)});
            }
        }
        break;
    }
    return Out;
}
sockaddr_in Endpoint(uint32 IP,int Number){
    sockaddr_in Addr{};Addr.sin_family=AF_INET;Addr.sin_port=htons(Number);Addr.sin_addr.s_addr=htonl(IP);return Addr;
}
void Release(SOCKET& Sock){if(Sock!=INVALID_SOCKET)closesocket(Sock);Sock=INVALID_SOCKET;}
bool AsyncSocket(SOCKET Sock){u_long On=1;return ioctlsocket(Sock,FIONBIO,&On)==0;}
SOCKET Bound(uint32 IP,int Number,bool TCP){
    SOCKET Sock=socket(AF_INET,TCP?SOCK_STREAM:SOCK_DGRAM,0);
    sockaddr_in Addr=Endpoint(IP,Number);
    int On=1;
    setsockopt(Sock,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<char*>(&On),sizeof(On));
    if(!TCP)setsockopt(Sock,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<char*>(&On),sizeof(On));
    if(!AsyncSocket(Sock) || bind(Sock,reinterpret_cast<sockaddr*>(&Addr),sizeof(Addr)) || (TCP && listen(Sock,Seats)))Release(Sock);
    return Sock;
}
struct Link {
    SOCKET Sock=INVALID_SOCKET;
    bool Joined=false,Connecting=false,Failed=false;
    double Seen=0,ActionAt=0,BladeUntil=0;
    int SwordBeat=0;
    TArray<uint8> Out,Input;
    int Sent=0;
    void Drop(){Release(Sock);*this=Link();}
    void Send(const Msg& M){
        if(Out.Num()>16*1024*1024){Failed=true;return;}
        Out.Append(reinterpret_cast<const uint8*>(&M),sizeof(M));
    }
    bool Pump(double Now){
        if(Failed || Now-Seen>20)return false;
        if(Connecting){
            WSAPOLLFD FD{Sock,POLLWRNORM,0};
            if(WSAPoll(&FD,1,0)<=0)return true;
            if(!(FD.revents&POLLWRNORM) || (FD.revents&(POLLERR|POLLHUP)))return false;
            Connecting=false;
        }
        if(Sent<Out.Num()){
            int N=send(Sock,reinterpret_cast<char*>(Out.GetData()+Sent),Out.Num()-Sent,0);
            if(N>0)Sent+=N;else if(WSAGetLastError()!=WSAEWOULDBLOCK)return false;
            if(Sent==Out.Num()){Sent=0;Out.Reset();}
        }
        char Bytes[32768];
        for(int J=0;J<8 && Input.Num()<512*1024;J++){
            int N=recv(Sock,Bytes,sizeof(Bytes),0);
            if(N==0)return false;
            if(N<0)return WSAGetLastError()==WSAEWOULDBLOCK;
            Input.Append(reinterpret_cast<uint8*>(Bytes),N);
        }
        return true;
    }
};
struct Scout {
    FVector Feet=FVector::ZeroVector;
    int Yaw=0,Style=-1;
    float Phase=0,Reach=0;
    int PoseCode=0;
    bool Present=false;
    double SafeUntil=0,NextAid=0;
};
struct Listing {uint32 IP;int Seed,Count,Hard,Challenge;double Seen;};
}
struct FCamp {
    TArray<CampNet::Net> Nets;
    SOCKET Discovery=INVALID_SOCKET;
    TArray<SOCKET> Listeners;
    CampNet::Link Links[CampNet::Seats];
    CampNet::Scout Players[CampNet::Seats];
    TArray<CampNet::Listing> List;
    TMap<int,int> Blocks;
    TSet<int> Refresh;
    double Next=0,ScanAt=0,SyncAt=0,OlderUntil=0;
    int TownProgress[4]={};
    int LastMender=0,ReportedRepairs=0,ReportedTraps=0;
    bool Loopback;
    FCamp(bool Testing):Loopback(Testing){
        WSADATA Wsa{};
        WSAStartup(MAKEWORD(2,2),&Wsa);
        Nets=CampNet::Networks(Testing);
    }
    ~FCamp(){
        CampNet::Release(Discovery);
        for(auto& S:Listeners)CampNet::Release(S);
        for(auto& L:Links)L.Drop();
        WSACleanup();
    }
    bool LocalIP(uint32 IP)const{
        if(!Loopback && !CampNet::PrivateIP(IP))return false;
        for(auto N:Nets)if((N.IP&N.Mask)==(IP&N.Mask))return true;
        return false;
    }
    int Count()const{
        int N=1;for(const auto& Other:Players)N+=Other.Present;return N;
    }
    void Broadcast(const CampNet::Msg& M){for(auto& L:Links)if(L.Joined)L.Send(M);}
};

void AValePawn::CloseCamp(){
    for(auto& Part:Scouts)if(Part)Part->SetVisibility(false,true);
    Camp.Reset();Hosting=ReadyLAN=false;
    if(SiegeId>=0 && !Visiting)UpdateTeam(1,1);
}
void AValePawn::CampScreen(){
    CampTitle=Menu==11;
    if(!Camp && SiegeId>=0)CampStatus=TEXT("Invite friends to defend this fort together.");
    BrowseCamp();
    Open(17);
}
void AValePawn::BrowseCamp(){
    if(!Camp && SiegeId<0 && !Visiting && !Hosting){
        Camp=MakeShared<FCamp>(Test);
        Camp->Discovery=CampNet::Bound(Test?0x7f000001:0,0,false);
        CampStatus=Camp->Nets.IsEmpty()?TEXT("No private Wi-Fi or Ethernet connection."):TEXT("Looking for open worlds nearby...");
    }
}
int AValePawn::NearbyCount() const{
    return Camp && !Hosting && !Visiting?Camp->List.Num():0;
}
void AValePawn::NearbyLabel(int Index,FString& Title,FString& Info) const{
    if(Index<0 || Index>=NearbyCount())return;
    const auto& G=Camp->List[Index];
    Title=G.Challenge>=0?FString(Vale::Trials[G.Challenge].Title):WorldLabel(G.Seed,FString());
    Info=FString::Printf(TEXT("%s   /   %d of 8   /   PC %u"),G.Challenge>=0?TEXT("Co-op"):G.Hard?TEXT("Survive"):TEXT("Explore"),G.Count,G.IP&255);
}
void AValePawn::HostCamp(){
    using namespace CampNet;
    if(Visiting || Menu==13)return;
    CloseCamp();
    Camp=MakeShared<FCamp>(Test);
    for(auto N:Camp->Nets){
        auto S=Bound(N.IP,LanPort,true);
        if(S!=INVALID_SOCKET)Camp->Listeners.Add(S);
    }
    Camp->Discovery=Bound(Test?0x7f000001:0,LanPort,false);
    if(Camp->Listeners.IsEmpty() || Camp->Discovery==INVALID_SOCKET){
        CloseCamp();CampScreen();CampStatus=TEXT("Cannot host. Check your LAN and port 42765.");return;
    }
    Hosting=true;
    Open(0);Tell(TEXT("World open to LAN   /   F9 to manage"),4);
}
void AValePawn::VisitCamp(int Index){
    if(!Camp || !Camp->List.IsValidIndex(Index) || Visiting || Hosting)return;
    auto Game=Camp->List[Index];
    Save();if(Dirty && !Test){SaveIssue=CampStatus=TEXT("Save failed. Still in your world.");return;}
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,
        FString::Printf(TEXT("ValeSeed=%d?ValeCamp=%u?ValeRun=%d"),Game.Seed,Game.IP,Game.Challenge));
}
void AValePawn::ConnectCamp(uint32 Address){
    using namespace CampNet;
    Camp=MakeShared<FCamp>(Test);
    auto& L=Camp->Links[0];
    auto Addr=Endpoint(Address,LanPort);
    CampStatus=TEXT("Joining the host's world...");
    L.Sock=socket(AF_INET,SOCK_STREAM,0);L.Seen=FPlatformTime::Seconds();
    if(!Camp->LocalIP(Address) || !AsyncSocket(L.Sock) ||
        (connect(L.Sock,reinterpret_cast<sockaddr*>(&Addr),sizeof(Addr)) && WSAGetLastError()!=WSAEWOULDBLOCK)){
        CloseCamp();CampStatus=TEXT("Could not reach this LAN world.");return;
    }
    L.Connecting=true;L.Send({Hello,WorldSeed,SiegeId});
}
TArray<FString> AValePawn::CampRows() const{
    TArray<FString> Rows;
    if(Visiting)Rows.Add(TEXT("Leave world"));
    else if(Hosting)Rows.Add(TEXT("Stop hosting"));
    else{
        Rows.Add(SiegeId>=0?TEXT("Open challenge to LAN"):TEXT("Open this world to LAN"));
        if(Camp)for(auto G:Camp->List){
            if(G.Challenge>=0)Rows.Add(FString::Printf(TEXT("Join   %s   /   Co-op   /   %d of 8   /   PC %u"),Vale::Trials[G.Challenge].Title,G.Count,G.IP&255));
            else Rows.Add(FString::Printf(TEXT("Join   %s   /   %s   /   %d of 8   /   PC %u"),*WorldLabel(G.Seed,FString()),G.Hard?TEXT("Survive"):TEXT("Explore"),G.Count,G.IP&255));
        }
    }
    Rows.Add(TEXT("Back"));
    return Rows;
}
void AValePawn::CampMenu(APlayerController* PC){
    auto Press=[this,PC](FKey K){return PadPress.Contains(K)||PC->WasInputKeyJustPressed(K);};
    int N=CampRows().Num(),W,H;
    PC->GetViewportSize(W,H);Vale::Layout L(W,H);float X,Y;int Over=-1;
    if(Pointer(PC,X,Y)){
        X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S-82;
        if(FMath::Abs(X)<302 && Y>=0 && Y<N*48 && FMath::Fmod(Y,48.f)<42)Over=int(Y/48);
    }
    if(Over>=0 && Over!=Hover)Choice=Over;
    Hover=Over;Choice=(Choice+N+Press(EKeys::Down)-Press(EKeys::Up))%N;
    int Pick=Press(EKeys::Enter)?Choice:Press(EKeys::LeftMouseButton)?Over:-1;
    if(Press(EKeys::Escape)||Pick==N-1){if(!Hosting&&!Visiting)CloseCamp();Open(SiegeId>=0?14:CampTitle?11:5);Choice=SiegeId>=0?1:4;return;}
    if(Pick<0)return;
    if(Visiting){StartRun(-1);return;}
    if(Hosting){CloseCamp();Open(0);Tell(TEXT("LAN closed"));return;}
    if(Pick==0)HostCamp();else VisitCamp(Pick-1);
}
bool AValePawn::CamperAt(FIntVector Cell)const{
    if(!Hosting || !Camp)return false;
    FBox Box(FVector(Cell)+FVector(.001),FVector(Cell)+FVector(.999));
    for(int I=1;I<CampNet::Seats;I++){
        auto& P=Camp->Players[I];
        if(P.Present && Box.Intersect(FBox(P.Feet-FVector(.3,.3,0),P.Feet+FVector(.3,.3,1.8))))return true;
    }
    return false;
}
void AValePawn::CampAction(Request Kind,FIntVector Cell,int Item){
    static_assert(int(Request::Aid)==CampNet::Aid && int(Request::Again)==CampNet::Again && int(Request::Mend)==CampNet::Mend && int(Request::Edit)==CampNet::Edit && int(Request::Switch)==CampNet::Switch &&
        int(Request::Attack)==CampNet::Attack && int(Request::Make)==CampNet::Make);
    if(Visiting && ReadyLAN && Camp)Camp->Links[0].Send({int(Kind),Cell.X,Cell.Y,Cell.Z,Item,int(Data->Look.Pitch*100),int(Data->Look.Yaw*100)});
}

void AValePawn::ShardHeal()
{
    if(!Survival)return;
    if(ActingScout && !Visiting){
        if(Camp && ActingScout<CampNet::Seats)Camp->Links[ActingScout].Send({CampNet::ShardLife});
        return;
    }
    if(Health>0 && !FallenScout())Health=FMath::Min(100.f,Health+5.f);
}

void AValePawn::CastStaff(FVector Eye,FVector Axis)
{
    if(Locked(Vale::Staff) || !Spend(Vale::Staff,1))return;
    FVector End=Eye+Axis*36,Impact;
    if(Strike(Eye,End,.075,Impact,38,false,Vale::Staff))End=Impact;
    StaffRays.Add({Eye,End,float(GetWorld()->GetTimeSeconds()),ActingScout==0});
    Effect(Sfx::Magic,ActingScout?.32f:.72f);
    if(Camp && !Visiting){
        CampNet::Msg Ray{CampNet::StaffBeam};
        Ray.Locate(Eye);
        Ray.D=FMath::RoundToInt32(End.X*1000);
        Ray.E=FMath::RoundToInt32(End.Y*1000);
        Ray.F=FMath::RoundToInt32(End.Z*1000);
        Ray.G=ActingScout;
        Camp->Broadcast(Ray);
    }
}

void AValePawn::ReceiveAid(int Sender,int Patients,int Devices){
    bool Healed=(Patients&(1<<ScoutId)) && !FallenScout();
    if(Healed){
        Health=FMath::Min(100.f,Health+20);
        Burst(FIntVector(FMath::FloorToInt32(Data->Feet.X),FMath::FloorToInt32(Data->Feet.Y),FMath::FloorToInt32(Data->Feet.Z)),Vale::Mint,true);
    }
    Tell(FString::Printf(TEXT("Scout %d   /   %d healed   /   %d traps reset"),Sender+1,int(FMath::CountBits64(uint64(Patients))),Devices),2);
    Sound(true,Vale::Mint);
    if(Test)UE_LOG(LogTemp,Display,TEXT("FIELD sender=%d patients=%d traps=%d hp=%.0f"),Sender,Patients,Devices,Health);
}

// Use one nearest hazard per listener so a whole wall of spikes stays quiet.
void AValePawn::ListenForTrap(const FBox& Zone){
    for(int I=0;I<(Hosting && Camp?CampNet::Seats:1);I++){
        if(I && !Camp->Players[I].Present)continue;
        const FVector Ear=(I?Camp->Players[I].Feet:Data->Feet)+FVector(0,0,.85);
        TrapRangeSq[I]=FMath::Min(TrapRangeSq[I],Zone.ComputeSquaredDistanceToPoint(Ear));
    }
}

void AValePawn::PlayTrapTicks(){
    for(int I=0;I<(Hosting && Camp?CampNet::Seats:1);I++){
        if((I && !Camp->Players[I].Present) || (SiegeId>=0 && (DownMask&(1<<I))))continue;
        if(MachineClock<NextTrapTick[I] || TrapRangeSq[I]>=81.)continue;
        const float Gain=.16f*(1.f-FMath::SmoothStep(1.f,9.f,float(FMath::Sqrt(TrapRangeSq[I]))));
        if(Gain<.004f)continue;
        NextTrapTick[I]=MachineClock+1.65f;
        if(I)Camp->Links[I].Send({CampNet::TrapPulse,FMath::RoundToInt(Gain*1000.f)});
        else Effect(Sfx::TrapTick,Gain);
    }
}

void AValePawn::FieldAid(int Sender){
    using namespace CampNet;
    if(SiegeId<0 || Menu || HostPaused || !WaveNo || AidWait>0 || (DownMask&(1<<Sender)))return;
    if(Visiting){CampAction(Request::Aid,FIntVector::ZeroValue,WaveNo);return;}
    const FVector OriginPoint=Sender?Camp->Players[Sender].Feet:Data->Feet;
    ScoutHP[0]=FMath::CeilToInt(Health);
    int Patients=0;
    for(int I=0;I<Seats;I++){
        if((DownMask&(1<<I)) || ScoutHP[I]<=0 || ScoutHP[I]>=100)continue;
        if(I && (!Hosting || !Camp || !Camp->Players[I].Present))continue;
        if(FVector::DistSquared(OriginPoint,I?Camp->Players[I].Feet:Data->Feet)<=64)Patients|=1<<I;
    }
    int Devices=0;
    while(Devices<2){
        double Best=64;bool Found=false;FIntVector Nearest{};
        for(auto Q:BrokenTraps){
            double D=FVector::DistSquared(OriginPoint,FVector(Q)+FVector(.5));
            if(D<=Best && At(Q)>=Vale::LaserBlock){Nearest=Q;Best=D;Found=true;}
        }
        if(!Found)break;
        if(!RepairTrap(Nearest))break;
        ++Devices;
    }
    if(!Patients && !Devices){
        if(Sender)Camp->Links[Sender].Send({Aid,Sender});
        else Tell(TEXT("No injured scouts or offline traps within 8 blocks"),1.5f);
        return;
    }
    AidWait=14;++AidUses;TrapsReset+=Devices;
    ReceiveAid(Sender,Patients,Devices);
    if(Hosting)Camp->Broadcast({Aid,Sender,Patients,Devices});
}

void AValePawn::CampTick(float Dt){
    using namespace CampNet;
    auto& NetState=*Camp;
    const double Now=FPlatformTime::Seconds();
    if(!Visiting){
        auto UDP=NetState.Discovery;
        if(!Hosting && Now>=NetState.ScanAt){
            NetState.ScanAt=Now+1;
            int Removed=NetState.List.RemoveAll([Now](auto& G){return Now-G.Seen>4;});
            if(Removed && ((Menu==11 && Choice>=6) || Menu==17)){Choice=0;Hover=-1;}
            for(auto N:NetState.Nets){
                auto Dest=Endpoint(N.IP|~N.Mask,LanPort);
                Msg Probe{Find};
                // Older hosts ignore new packets. Probe only for discovery, never join.
                for(uint32 Tag:LegacyTags){
                    Probe.Tag=Tag;
                    sendto(UDP,reinterpret_cast<char*>(&Probe),sizeof(Probe),0,reinterpret_cast<sockaddr*>(&Dest),sizeof(Dest));
                }
                Probe.Tag=Magic;
                sendto(UDP,reinterpret_cast<char*>(&Probe),sizeof(Probe),0,reinterpret_cast<sockaddr*>(&Dest),sizeof(Dest));
            }
        }
        for(int J=0;J<32;J++){
            sockaddr_in Src{};int Len=sizeof(Src);Msg M{};
            int Bytes=recvfrom(UDP,reinterpret_cast<char*>(&M),sizeof(M),0,reinterpret_cast<sockaddr*>(&Src),&Len);
            if(Bytes<0)break;
            uint32 IP=ntohl(Src.sin_addr.s_addr);
            if(Bytes!=sizeof(M)||!NetState.LocalIP(IP))continue;
            if(M.Tag!=Magic){
                if(!Hosting && M.Op==WorldOffer && ntohs(Src.sin_port)==LanPort)
                    for(uint32 Tag:LegacyTags)if(M.Tag==Tag)NetState.OlderUntil=Now+4;
                continue;
            }
            if(Hosting && Menu!=13 && M.Op==Find){
                Msg ReplyMsg{WorldOffer,WorldSeed,NetState.Count(),Survival,SiegeId};
                sendto(UDP,reinterpret_cast<char*>(&ReplyMsg),sizeof(M),0,reinterpret_cast<sockaddr*>(&Src),Len);
            }else if(!Hosting && M.Op==WorldOffer && ntohs(Src.sin_port)==LanPort && M.A>=0 && M.A<=99999999 && M.B>0 && M.B<Seats && M.D>=-1 && M.D<8){
                auto* G=NetState.List.FindByPredicate([IP](auto& Entry){return Entry.IP==IP;});
                if(!G && NetState.List.Num()<6)G=&NetState.List.AddDefaulted_GetRef();
                if(G)*G={IP,M.A,M.B,M.C,M.D,Now};
            }
        }
        if(!Hosting){
            if(NetState.List.Num())CampStatus=TEXT("Select a world to join in progress.");
            else if(NetState.OlderUntil>Now)CampStatus=TEXT("Older host found. Update both PCs to Alpha 1.5.1.");
            else if(CampStatus.StartsWith(TEXT("Select")) || CampStatus.StartsWith(TEXT("Older")))CampStatus=TEXT("Looking for open worlds nearby...");
            return;
        }
        for(auto Server:NetState.Listeners){
            sockaddr_in Src{};int Len=sizeof(Src);
            SOCKET NewSocket=accept(Server,reinterpret_cast<sockaddr*>(&Src),&Len);
            if(NewSocket==INVALID_SOCKET)continue;
            int Id=1;while(Id<Seats && NetState.Links[Id].Sock!=INVALID_SOCKET)Id++;
            if(Id==Seats || !NetState.LocalIP(ntohl(Src.sin_addr.s_addr)) || !AsyncSocket(NewSocket)){Release(NewSocket);continue;}
            NetState.SyncAt=0;NetState.Links[Id].Sock=NewSocket;NetState.Links[Id].Seen=Now;
        }
    }

    auto Unpack=[](int Key){
        int Flat=((Key%(Vale::Size*Vale::Size))+Vale::Size*Vale::Size)%(Vale::Size*Vale::Size);
        return FIntVector(Flat%Vale::Size-Vale::Origin,Flat/Vale::Size-Vale::Origin,(Key-Flat)/(Vale::Size*Vale::Size));
    };
    auto BlockMessage=[&](int Key,int Value){
        auto P=Unpack(Key);return Msg{Cell,P.X,P.Y,P.Z,Value&255,(Value>>8)&255,(Value>>16)&1,(Value>>17)&1};
    };
    // Snapshot and subsequent patches use the same cell representation, including deep edits.
    if(Hosting && Now>=NetState.SyncAt){
        NetState.SyncAt=Now+.25;
        auto Track=[&](int Key){
            auto P=Unpack(Key);
            int Value=At(P)+256*Data->Machines.FindRef(P)+(BrokenTraps.Contains(P)?65536:0)+(FortPieces.Contains(P)?131072:0);
            auto* Old=NetState.Blocks.Find(Key);
            if(Old && *Old==Value)return;
            NetState.Blocks.Add(Key,Value);NetState.Broadcast(BlockMessage(Key,Value));
        };
        for(auto& Pair:Data->Changes)Track(Pair.Key);
        for(int I=0;I<Data->Built.Num() && I<4;I++){
            auto& Progress=NetState.TownProgress[I];
            while(Progress<Data->Built[I] && PlansByTown[I].IsValidIndex(Progress)){
                auto P=PlansByTown[I][Progress++].Key;Track(Vale::Index(P.X,P.Y,P.Z));
            }
        }
        for(auto& Pair:NetState.Blocks)if(!Data->Changes.Contains(Pair.Key)){
            auto P=Unpack(Pair.Key);
            if((Pair.Value&255)!=At(P)){Pair.Value=At(P);NetState.Broadcast(BlockMessage(Pair.Key,Pair.Value));}
        }
    }
    auto ApplyPose=[&](int Id,const Msg& M){
        if(Id<0 || Id>=Seats || Id==ScoutId || !Valid(M.Pos()) || M.E<0 || M.E>49999)return;
        auto& P=NetState.Players[Id];
        if(!P.Present)P.SafeUntil=Now+3;
        if(Hosting && SiegeId>=0)ScoutHP[Id]=FMath::Clamp(M.G,0,100);
        P.Feet=M.Pos();P.Yaw=M.D%36000;P.Reach=M.F?1.f:0.f;
        P.PoseCode=FMath::Clamp(M.H,0,603*int(Vale::GearCount));
        if(Scouts.Num()<Seats)Scouts.SetNum(Seats);
        if(!Scouts[Id]){
            Scouts[Id]=NewObject<UProceduralMeshComponent>(this);
            Scouts[Id]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Scouts[Id]->RegisterComponent();
        }
        if(P.Style!=M.E){
            P.Style=M.E;
            TGuardValue<TArray<int32>> Style(Data->Style,{M.E/10000,M.E/1000%10,M.E/100%10,M.E/10%10,M.E%10%4});
            Character(Id);
        }
        if(!P.Present)Scouts[Id]->SetWorldLocation(P.Feet*100);
        P.Present=true;Scouts[Id]->SetVisibility(true,true);
    };
    auto Hide=[&](int Id){
        if(Id<0||Id>=Seats)return;
        NetState.Players[Id].Present=false;
        if(Scouts.IsValidIndex(Id) && Scouts[Id])Scouts[Id]->SetVisibility(false,true);
    };
    auto AcceptAction=[&](int Id,const Msg& M){
        auto& L=NetState.Links[Id];
        auto& P=NetState.Players[Id];
        if(M.Op==Aid){
            if(P.Present && SiegeId>=0 && M.D==WaveNo && FVector::DistSquared(P.Feet,Fort)<=1024 && Now>=P.NextAid){
                P.NextAid=Now+.3;FieldAid(Id);
            }
            return;
        }
        if(Now<L.ActionAt || !P.Present || (SiegeId>=0 && (Menu || (DownMask&(1<<Id)) || FVector::Dist(P.Feet,Fort)>32)))return;
        TGuardValue<int> ByScout(ActingScout,Id);
        L.ActionAt=Now+.1;
        FVector Eye=P.Feet+FVector(0,0,1.61);
        if(M.Op==Mend){
            int Before=FortRepairs;
            MendHeart(P.Feet);
            if(FortRepairs>Before)NetState.LastMender=Id;
            return;
        }
        if(M.Op==Make){
            if(M.D<0 || M.D>=Vale::Plans || !Survival)return;
            int Backup[9];FMemory::Memcpy(Backup,Grid,sizeof(Grid));
            TGuardValue<int> HoldGear(Gear,Gear);
            TGuardValue<bool> HoldMode(Equipped,Equipped);
            SetGrid(M.D);Craft(M.D);FMemory::Memcpy(Grid,Backup,sizeof(Grid));return;
        }
        if(M.Op==Attack){
            int Tool=M.D;
            if(Tool==Vale::Staff){
                L.ActionAt=Now+.42;
                CastStaff(Eye,FRotator(M.E*.01,M.F*.01,0).Vector());
                return;
            }
            if(Tool!=Vale::Blade && Tool!=Vale::Lance && Tool!=Vale::Hammer && Tool!=Vale::Bow && Tool!=Vale::Volley)return;
            if(Locked(Tool))return;
            bool Ranged=Tool==Vale::Bow || Tool==Vale::Volley;
            L.ActionAt=Now+(Tool==Vale::Hammer?1.1:Tool==Vale::Lance?.55:.4);
            L.SwordBeat=Tool==Vale::Blade && Now<L.BladeUntil?(L.SwordBeat+1)%3:0;
            L.BladeUntil=Tool==Vale::Blade?Now+.9:0;
            FVector Impact,Axis=FRotator(M.E*.01,M.F*.01,0).Vector();
            LastSurface=-1;
            Strike(Eye,Eye+Axis*(Ranged?45.:Tool==Vale::Lance?5.8:3.3),Ranged?.09:.32,Impact,Ranged?35:SwingPower(Tool,L.SwordBeat),false,Tool);
            if(LastSurface>=0)L.Send({ContactCue,Tool,LastSurface,int(SiegeId>=0 && FortPieces.Contains(FIntVector(
                FMath::FloorToInt32(Impact.X+Axis.X*.001),FMath::FloorToInt32(Impact.Y+Axis.Y*.001),FMath::FloorToInt32(Impact.Z+Axis.Z*.001))))});
            return;
        }
        FIntVector Q(M.A,M.B,M.C);
        if(!Vale::In(Q) || Q.Z==Vale::Bottom || FVector::Dist(Eye,FVector(Q)+FVector(.5))>9 || InFlight(Q))return;
        int B=At(Q);
        if(M.Op==Switch){
            if(B>=Vale::Lever && B!=Vale::Hatch && B!=Vale::Reliquary)Operate(Q);
            return;
        }
        if(M.Op!=Edit)return;
        if(!M.D){
            if(B && B!=Vale::Hatch && B!=Vale::Reliquary)Mine(Q,Vale::Pick,true);
            return;
        }
        if(M.D<1 || M.D>=Vale::Count || M.D==Vale::BedEnd || (M.D>=Vale::LiveLever && M.D<Vale::LaserBlock))return;
        auto Empty=[&](FIntVector V){
            if(!Vale::In(V)||CamperAt(V)||InFlight(V)||(At(V)&&At(V)!=Vale::Water))return false;
            FBox Area(FVector(V)+FVector(.001),FVector(V)+FVector(.999));
            return !Occupied(Area) && Touching(Area)<0 && !Area.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8)));
        };
        if(!Empty(Q)){
            if(SiegeId>=0){
                FBox Box(FVector(Q)+FVector(.001),FVector(Q)+FVector(.999));
                L.Send({Denied,Touching(Box)>=0?1:CamperAt(Q)?2:B?3:0});
            }
            return;
        }
        if(M.D==Vale::Bed){
            auto End=Q+FIntVector(1,0,0);
            if(!Empty(End))return;
            Change(End,Vale::BedEnd,true);
        }
        Change(Q,uint8(M.D),true);
        if(SiegeId>=0)++FortBuilt;
    };
    auto Handle=[&](int Id,const Msg& M){
        auto& L=NetState.Links[Id];
        if(M.Tag!=Magic)return false;
        if(Hosting){
            if(!L.Joined){
                if(M.Op!=Hello || M.A!=WorldSeed || M.B!=SiegeId || Menu==13)return false;
                L.Joined=true;
                Msg Start{Welcome};Start.Locate(Data->Feet);Start.D=Id;Start.E=Survival;
                if(SiegeId>=0)Start.Locate(ScoutStart(Id));
                L.Send(Start);
                if(SiegeId>=0){Msg Base{BaseCamp};Base.Locate(Fort);L.Send(Base);}
                for(auto& Pair:NetState.Blocks)L.Send(BlockMessage(Pair.Key,Pair.Value));
                L.Send({Ready});
                Tell(FString::Printf(TEXT("Scout %d joined your world"),Id+1));
                return true;
            }
            if(M.Op==Player)ApplyPose(Id,M);
            else if(M.Op==Fallen && SiegeId>=0 && M.A==WaveNo && Menu!=13 && NetState.Players[Id].Present){
                DownMask|=1<<Id;
            }else if(M.Op==Again && SiegeId>=0 && Menu==13)RematchMask|=1<<Id;
            else AcceptAction(Id,M);
            return true;
        }
        if(!L.Joined){
            if(M.Op!=Welcome || !Valid(M.Pos()) || M.D<1 || M.D>=Seats)return false;
            L.Joined=true;ScoutId=M.D;Data->Feet=M.Pos();Survival=M.E!=0;
            Data->Style[1]=(ScoutId+1)%10;Character();
            for(int J=0;J<Herd.Num();J++)Stow(J);
            CampStatus=TEXT("Building the shared world...");
            return true;
        }
        if(M.Op==TrapPulse){
            if(!Menu && !HostPaused && !FallenScout() && M.A>0 && M.A<=160 && NextRemoteTrapTick<=GetWorld()->GetTimeSeconds()){
                Effect(Sfx::TrapTick,M.A*.001f);
                NextRemoteTrapTick=GetWorld()->GetTimeSeconds()+1.f;
            }
        }else if(M.Op==AidState && SiegeId>=0){
            AidWait=FMath::Clamp(M.A,0,14000)*.001f;
            AidUses=M.B;TrapsReset=M.C;
            for(int I=0;I<8;I++)ScoutHP[I]=FMath::Min(100,int((uint32(I<4?M.D:M.E)>>(8*(I%4)))&255));
        }else if(M.Op==Aid && SiegeId>=0 && M.A>=0 && M.A<Seats && M.B>=0 && M.B<256 && M.C>=0 && M.C<=2){
            if(M.B || M.C)ReceiveAid(M.A,M.B,M.C);
            else Tell(TEXT("No injured scouts or offline traps within 8 blocks"),1.5f);
        }else if(M.Op==TeamRecap && SiegeId>=0){
            FortDamage=M.A;FortKills=M.B;FortAssists=M.C;FortTraps=M.D;
            if(M.E>FortRepairs && HaveTimer && M.H>=0 && M.H<Seats)
                Tell(FString::Printf(TEXT("Scout %d repaired the Heart"),M.H+1),1.2f);
            else if(M.D>FortTraps && !FortTraps && HaveTimer)Tell(TEXT("First trap hit!"),1.f);
            FortRepairs=M.E;FortBuilt=M.F;RematchMask=M.G&254;
        }else if(M.Op==Denied && SiegeId>=0)Tell(M.A==1?TEXT("Animal in the way"):M.A==2?TEXT("Scout in the way"):
            M.A==3?TEXT("Block already there"):TEXT("Placement blocked   /   Try a clear space"),1.8f);
        else if(M.Op==ContactCue && M.A>=0 && M.A<Vale::GearCount && M.B>=0 && M.B<Vale::Count){
            ContactAudio(M.A,M.B);
            if(M.C && SiegeId>=0)Tell(TEXT("Fort piece   /   Use a pick to remove"),.85f);
        }else if(M.Op==BaseCamp && SiegeId>=0 && Valid(M.Pos())){
            Fort=M.Pos();
        }else if(M.Op==HeartState && SiegeId>=0 && Valid(M.Pos())){
            if(M.D<0 || M.D>100 || M.E<0 || M.E>2 || M.F<0 || M.F>6)return false;
            if(M.D<HeartHP)Sound(false,Vale::Granite);
            HeartHP=M.D;Patches=M.E;BreachKind=M.F;BreachAt=M.Pos();
            BreachLeft=FMath::Clamp(M.G,0,10000)*.001f;
            RepairWait=FMath::Clamp(M.H,0,8000)*.001f;
        }else if(M.Op==TrialState && SiegeId>=0){
            auto& Rule=Vale::Trials[SiegeId];
            if(M.A<0 || M.A>Rule.Waves || M.B<0 || M.B>Rule.Build*1000 || M.C<0 || M.C>3 || M.D<1 || M.D>Seats)return false;
            if(Menu==13)return true;
            int Before=FMath::CeilToInt(RoundTime);
            if(HaveTimer && M.A>WaveNo)StartWave(M.A);
            WaveNo=M.A;RaidSide=(WorldSeed+WaveNo*3)&3;RoundTime=M.B*.001f;
            int Number=FMath::CeilToInt(RoundTime);
            if(M.C==0 && Number>0 && Number<=10 && (!HaveTimer || Before!=Number))CountdownCue(Number);
            bool WasPaused=HostPaused;
            HaveTimer=true;HostPaused=M.C==1;
            if(WasPaused!=HostPaused && IsValid(CountdownVoice))CountdownVoice->SetPaused(HostPaused);
            UpdateTeam(M.D,M.E&255);
            DownMask|=M.F&255;
            if(M.C>=2)FinishRun(M.C==2);
        }else if(M.Op==Cell){
            FIntVector Q(M.A,M.B,M.C);
            if(!Vale::In(Q) || M.D<0 || M.D>=Vale::Count || M.E<0 || M.E>11)return false;
            if(SiegeId>=0 && M.G==1 && M.D && M.D!=Vale::Water)FortPieces.Add(Q);
            else FortPieces.Remove(Q);
            if(M.F && M.D>=Vale::LaserBlock)BrokenTraps.Add(Q);else BrokenTraps.Remove(Q);
            int Key=Vale::Index(Q.X,Q.Y,Q.Z);
            if(Key>=0)Cells[Key]=M.D;
            Data->Changes.Add(Key,M.D);Currents.Remove(Key);Disturb(Q);
            if(Q.Z<=0)NoteDepth(Key);
            if(M.D==Vale::Lantern)Lamps.Add(Q);else Lamps.Remove(Q);
            ++BlockRevision;LampTimer=0;
            if(M.D>=Vale::Lever)Data->Machines.Add(Q,M.E);else Data->Machines.Remove(Q);
            for(int Y=(Q.Y+Vale::Origin-1)/16;Y<=FMath::Min(79,(Q.Y+Vale::Origin+1)/16);Y++)
                for(int X=(Q.X+Vale::Origin-1)/16;X<=FMath::Min(79,(Q.X+Vale::Origin+1)/16);X++)
                    if(Detail[X+Vale::Across*Y]==2)NetState.Refresh.Add(X+Vale::Across*Y);
        }else if(M.Op==Ready && !ReadyLAN){
            ReadyLAN=true;
            if(SiegeId<0)for(auto Axis:Vale::MachineAxes)if(!Axis.Z && !Overlap(Data->Feet+FVector(Axis)*2)){
                Data->Feet+=FVector(Axis)*2;break;
            }
            while(Overlap(Data->Feet) && Data->Feet.Z<Vale::Height)Data->Feet.Z++;
            SetActorLocation(Data->Feet*100);Stream(true);
            Tell(FString::Printf(TEXT("Connected   /   Scout %d   /   F9 to leave"),ScoutId+1),4);
        }else if(M.Op==Player)ApplyPose(M.G,M);
        else if(M.Op==Gone)Hide(M.A);
        else if(M.Op==Clock){
            Data->Hour=FMath::Clamp(M.A,0,23999)*.001f;
            bool UpdateOutfit=Survival!=(M.B!=0) || Data->Made!=M.C;
            Survival=M.B!=0;
            Data->Made=M.C & ((1<<Vale::Plans)-1);Data->PickTier=FMath::Clamp(M.D,2,5);
            if(UpdateOutfit){
                if(Locked(Gear))Gear=Vale::Pick;
                Character();HandId=-1;
            }
        }else if(M.Op==Stock){
            auto Safe=[](int V){return FMath::Clamp(V,0,9999999);};
            Data->Wood=Safe(M.A);Data->Stone=Safe(M.B);Data->Fiber=Safe(M.C);
            Data->Shards=Safe(M.D);Data->Metal=Safe(M.E);Data->Gems=Safe(M.F);
        }else if(M.Op==ShardLife)ShardHeal();
        else if(M.Op==StaffBeam && Valid(M.Pos())){
            FVector End=FVector(M.D,M.E,M.F)*.001;
            if(FVector::DistSquared(M.Pos(),End)<=37*37 && StaffRays.Num()<64){
                StaffRays.Add({M.Pos(),End,float(GetWorld()->GetTimeSeconds()),M.G==ScoutId});
                Effect(Sfx::Magic,M.G==ScoutId?.72f:.32f);
            }
        }else if(M.Op==Hurt && Survival && Grace<=0 && Valid(M.Pos())){
            const bool Guarded=Blocking && CanGuard() && Raise>.65f &&
                FVector::DotProduct(FRotator(0,Data->Look.Yaw,0).Vector(),(M.Pos()-Data->Feet).GetSafeNormal2D())>.42;
            if(Guarded && !HeavyGrip()){
                Recoil=1;Grace=.4f;Sound(true,Vale::Copper);Tell(TEXT("Blocked!"),.7f);
            }else{
                int Damage=FMath::Clamp(M.D,1,100);
                if(Guarded){Damage=FMath::RoundToInt(Damage*.65f);Recoil=1;Tell(TEXT("Braced   /   35% blocked"),.65f);}
                Health=FMath::Max(0.f,Health-Damage*(100-Protection())*.01f);
                Recovery=8;Flash=.34f;Grace=.62f;Sound(false,Vale::Granite);
                if(Health<=0){if(SiegeId>=0)FallInSiege();else{Homeward();Health=100;Grace=8;Tell(TEXT("Back at camp"));}}
            }
        }else if(M.Op==Party && M.D>=0 && M.D<4 && Valid(M.Pos())){
            PatrolSite[M.D]=M.Pos();RouteType[M.D]=FMath::Clamp(M.E,0,3);PartyFlags[M.D]=M.F&3;
        }else if(M.Op==Local && Residents.IsValidIndex(M.D) && Valid(M.Pos())){
            auto& R=Residents[M.D];R.Feet=M.Pos();R.Yaw=M.E*.01;R.Active=M.F!=0;R.Stride=M.G*.01;
        }else if(M.Op==Beast && M.D>=0 && M.D<85){
            int J=M.D;
            if(Herd.Num()<=J)Herd.SetNum(J+1);
            auto& A=Herd[J];
            if(M.C<0){
                if(A.Pos.Z>=0){
                    // Visitors draw replicated poses without running Fit locally.
                    if(J<38 && M.H==0 && A.Health>0 && !A.Parts.IsEmpty()){
                        A.Bounds.Init();A.Hull.Reset();
                        FTransform Pose(FRotator(0,A.Turn,0),A.Pos);
                        for(auto& Part:A.Parts){A.Hull.Add(Part.TransformBy(Pose));A.Bounds+=A.Hull.Last();}
                        Shatter(J,false);
                    }
                    Stow(J);
                }
                return true;
            }
            if(!Valid(M.Pos()) || M.E<0 || M.E>=24000 || M.E%1000>=500 || M.F<1 || M.F>10000)return false;
            // Patrol variants 202..215 carry the armory tier and crown bit on the wire.
            const bool ScoutMsg=J>=53 && M.E/1000>=19 && M.E/1000<=22 && M.E%1000>=202 && M.E%1000<=215;
            int GearCode=ScoutMsg?M.E%1000-202:0;
            int Tier=GearCode/2;
            bool Crown=GearCode%2!=0;
            int Style=ScoutMsg?200:M.E%1000;
            bool New=A.KitTier!=Tier || A.Crowned!=Crown || A.Pos.Z<0 || A.Kind!=M.E/1000 || A.Variant!=Style || FMath::Abs(A.Scale-M.F*.001f)>.002f;
            float Stride=New?0:FMath::Min(1.,FVector::Dist2D(A.Pos,M.Pos())*4);
            A.Kind=M.E/1000;A.Variant=Style;A.KitTier=Tier;A.Crowned=Crown;A.Scale=M.F*.001f;A.Turn=M.G*.01;A.Health=FMath::Clamp(ScoutMsg?M.H&16383:M.H,0,10000);
            A.Pos=M.Pos();A.Phase+=Stride;
            if(New)Species(A.Kind,A.Variant,J);
            int PatrolPose=ScoutMsg?FMath::Clamp(M.H>>14,0,603*int(Vale::GearCount)):0;
            double Twist=PatrolPose?Blows::Pose(PatrolPose).Twist:0;
            FRotator Yaw(0,A.Turn,0);
            for(int K=0;K<3;K++){
                auto* Body=Wildlife[J*3+K].Get();
                Body->SetVisibility(true);
                double Step=K?FMath::Sin(A.Phase)*Stride*(K==1?1:-1):0;
                Body->SetWorldLocationAndRotation(A.Pos*100+Yaw.RotateVector(FVector(Step*7,0,0)),
                    K?Yaw:FRotator(0,A.Turn+Twist,0));
            }
            if(ScoutMsg)PosePatrol(J,PatrolPose);
        }
        return true;
    };
    for(int I=Visiting?0:1;I<(Visiting?1:Seats);I++){
        auto& L=NetState.Links[I];if(L.Sock==INVALID_SOCKET)continue;
        bool OK=L.Pump(Now);
        int LimitRecords=Visiting?4096:64,Used=0;
        while(OK && L.Input.Num()-Used>=int(sizeof(Msg)) && LimitRecords-->0){
            Msg M;FMemory::Memcpy(&M,L.Input.GetData()+Used,sizeof(M));Used+=sizeof(M);
            OK=Handle(I,M);L.Seen=Now;
        }
        if(Used)L.Input.RemoveAt(0,Used,EAllowShrinking::No);
        if(!OK){
            if(Visiting && SiegeId>=0 && Menu==13){Camp.Reset();return;}
            if(Visiting){CloseCamp();CampStatus=TEXT("Host disconnected. Your saves are safe.");return;}
            if(L.Joined){Hide(I);NetState.Broadcast({Gone,I});Tell(FString::Printf(TEXT("Scout %d left"),I+1));}
            L.Drop();
        }
    }
    for(int I=0;I<3 && NetState.Refresh.Num();I++){
        auto It=NetState.Refresh.CreateIterator();int Key=*It;It.RemoveCurrent();
        if(Detail[Key]==2)Rebuild(Key%Vale::Across,Key/Vale::Across);
    }
    for(int I=0;I<Seats;I++){
        auto& P=NetState.Players[I];if(!P.Present)continue;
        auto* Part=Scouts[I].Get();
        FVector Loc=Part->GetComponentLocation();
        float WeightValue=FMath::Min(1.,FVector::Dist2D(Loc,P.Feet*100)/12.);
        P.Phase+=Dt*WeightValue*12;
        Part->SetWorldLocationAndRotation(FMath::VInterpTo(Loc,P.Feet*100,Dt,17),FRotator(0,P.Yaw*.01,0));
        PoseWalker(9+I,P.Phase,WeightValue,P.Reach);
        PoseFighter(9+I,P.PoseCode);
        if(SiegeId>=0){
            if(DownMask&(1<<I))Part->SetVisibility(false,true);
            if(FortSight){
                auto* Mat=!FallenScout() && FVector::DistSquared(P.Feet,Data->Feet)<6.25?FortSight.Get():Land.Get();
                auto Tint=[&](UProceduralMeshComponent* Mesh){
                    if(Mesh->GetMaterial(0)!=Mat)Mesh->SetMaterial(0,Mat);
                };
                Tint(Part);
                for(auto& Child:Part->GetAttachChildren())if(auto* Mesh=Cast<UProceduralMeshComponent>(Child))Tint(Mesh);
            }
        }
    }
    if(Hosting && SiegeId>=0){
        int Mask=1;
        for(int I=1;I<Seats;I++)if(NetState.Players[I].Present)Mask|=1<<I;
        UpdateTeam(NetState.Count(),Mask);
    }
    if(Now<NetState.Next || (Visiting && !ReadyLAN))return;
    NetState.Next=Now+.066;
    int StyleCode=0;
    for(int V:Data->Style)StyleCode=10*StyleCode+V;
    Msg Self{Player};Self.Locate(Data->Feet);Self.D=int(Data->Look.Yaw*100);Self.E=StyleCode;Self.F=Swing>0;Self.H=AttackCode();
    if(!Self.H && Equipped && (Blows::Melee(Gear) || Gear==Vale::Bow || Gear==Vale::Volley || Gear==Vale::Staff))
        Self.H=Blows::Encode(Gear,0,1);
    if(Visiting){
        if(SiegeId>=0)Self.G=FMath::CeilToInt(Health);
        NetState.Links[0].Send(Self);
        CampStatus=FString::Printf(TEXT("Scout %d   /   %d players connected"),ScoutId+1,NetState.Count());
        return;
    }
    CampStatus=FString::Printf(TEXT("Hosting   /   %d of 8 players   /   Seed %d"),NetState.Count(),WorldSeed);
    if(SiegeId>=0){
        int State=Menu==13?(Won?2:3):Menu?1:0;
        Msg Core{HeartState};Core.Locate(BreachAt);Core.D=HeartHP;Core.E=Patches;Core.F=BreachKind;
        Core.G=int(BreachLeft*1000);Core.H=int(RepairWait*1000);NetState.Broadcast(Core);
        if(Menu==13 || FortRepairs!=NetState.ReportedRepairs || FortTraps!=NetState.ReportedTraps){
            NetState.Broadcast({TeamRecap,FortDamage,FortKills,FortAssists,FortTraps,FortRepairs,FortBuilt,RematchMask&ActiveMask,NetState.LastMender});
            NetState.ReportedRepairs=FortRepairs;NetState.ReportedTraps=FortTraps;NetState.LastMender=0;
        }
        ScoutHP[0]=FMath::CeilToInt(Health);
        int Packed[2]={};
        for(int I=0;I<Seats;I++)Packed[I/4]|=FMath::Clamp(ScoutHP[I],0,100)<<(8*(I%4));
        NetState.Broadcast({AidState,FMath::CeilToInt(AidWait*1000),AidUses,TrapsReset,Packed[0],Packed[1]});
        NetState.Broadcast({TrialState,WaveNo,FMath::Max(0,FMath::CeilToInt32(RoundTime*1000)),State,SiegePlayers,ActiveMask,DownMask});
    }
    NetState.Broadcast(Self);
    NetState.Broadcast({Stock,Data->Wood,Data->Stone,Data->Fiber,Data->Shards,Data->Metal,Data->Gems});
    NetState.Broadcast({Clock,int(Data->Hour*1000),Survival,Data->Made,Data->PickTier});
    for(int I=1;I<Seats;I++){
        auto& P=NetState.Players[I];if(!P.Present)continue;
        Msg Pose{Player};Pose.Locate(P.Feet);Pose.D=P.Yaw;Pose.E=P.Style;Pose.F=P.Reach>0;Pose.G=I;Pose.H=P.PoseCode;
        NetState.Broadcast(Pose);
    }
    for(int I=0;I<4;I++){
        Msg M{Party};M.Locate(PatrolSite[I]);M.D=I;M.E=RouteType[I];M.F=PartyFlags[I];NetState.Broadcast(M);
    }
    for(int I=0;I<Residents.Num();I++){
        auto& R=Residents[I];Msg M{Local};M.Locate(R.Feet);M.D=I;M.E=int(R.Yaw*100);M.F=R.Active;M.G=int(R.Stride*100);NetState.Broadcast(M);
    }
    for(int I=0;I<Herd.Num() && I<85;I++){
        auto& A=Herd[I];Msg M{Beast};M.Locate(A.Pos);M.D=I;M.E=1000*A.Kind+A.Variant;
        if(I>=53 && A.Scout())M.E+=2+2*A.KitTier+int(A.Crowned);
        M.F=int(A.Scale*1000);M.G=int(A.Turn*100);M.H=A.Health;
        if(I>=53 && A.Scout())M.H|=Blows::PatrolCode(A,I)<<14;
        NetState.Broadcast(M);
    }
}

// Use the real hunters, since they can leave the planned route to chase prey.
void AValePawn::TrailTick(float Dt){
    for(int Kind=0;Kind<2;Kind++){
        const bool Party=Kind==0;
        auto& Cue=Tracks[Kind];
        int LastSource=Cue.Id;
        bool WasAlert=Cue.Alerted;
        Cue.Range=1000;Cue.Id=-1;Cue.Alerted=false;
        Cue.Pulse=FMath::Max(0.f,Cue.Pulse-Dt);
        Cue.Cooldown-=Dt;
        const float Radius=Party?42:32;
        auto Consider=[&](int Id,FVector Feet){
            FVector Offset=Feet-Data->Feet;
            double Range=Offset.Size();
            if(Range>Radius || Range>=Cue.Range)return;
            Cue.Range=Range;Cue.Id=Id;
            Cue.Angle=FRotator::NormalizeAxis(Offset.Rotation().Yaw-Data->Look.Yaw);
        };
        if(Party && SiegeId<0){
            for(int I=53;I<Herd.Num() && I<85;I++){
                auto& A=Herd[I];
                if(A.Pos.Z>=0 && A.Health>0 && A.Kind>=19 && A.Variant==200)Consider((I-53)/8,A.Pos);
            }
        }else if(!Party && Camp && (Hosting || ReadyLAN)){
            for(int I=0;I<CampNet::Seats;I++)
                if(I!=ScoutId && Camp->Players[I].Present && !(DownMask&(1<<I)))Consider(I,Camp->Players[I].Feet);
        }
        if(Cue.Id<0)continue;
        Cue.Hostile=Party && (PartyFlags[Cue.Id]&1);
        Cue.Alerted=Cue.Hostile && (PartyFlags[Cue.Id]&2);
        Cue.Crown=Party && RouteType[Cue.Id]==3;
        bool Alarm=Cue.Alerted && !WasAlert;
        if(!Alarm && (Cue.Cooldown>0 || (!Party && Cue.Range<6 && LastSource>=0)))continue;
        Cue.Pulse=.55f;
        Cue.Cooldown=Party?(Cue.Alerted?2.3f:3.8f):6.5f;
        // Stereo foley. A light pair of gravel steps for scouts, a heavier
        // marching cluster and a short metal rattle for a hunting party.
        auto* Wave=NewObject<USoundWaveProcedural>();
        Wave->SetSampleRate(24000);Wave->NumChannels=2;Wave->Duration=.74f;
        TArray<int16> PCM;PCM.SetNumZeroed(17760*2);
        FRandomStream Noise(733+Cue.Id*41+Kind);
        float Pan=.88f*FMath::Sin(FMath::DegreesToRadians(Cue.Angle));
        float Gain=(Party?1.f:.68f)*(1.f-.56f*Cue.Range/Radius);
        for(int Beat=0;Beat<(Party?3:2);Beat++){
            int Start=Beat*(Party?4920:7440);
            float Low=0;
            for(int J=0;J<6720;J++){
                float T=J/24000.f;
                float Grain=Noise.FRandRange(-1.f,1.f);
                Low=.89f*Low+.11f*Grain;
                float Boot=FMath::Sin((Party?610:890)*T/(1+2*T))*FMath::Exp(-32*T);
                float Mix=Boot*.6f+(Low*1.45f+Grain*.09f)*FMath::Exp(-19*T);
                if(Party && Beat==2)Mix+=.23f*FMath::Exp(-18*T)*(FMath::Sin(9250*T)+FMath::Sin((Cue.Crown?15432:12123)*T));
                float Value=13500*Mix*Gain*FMath::Min(1.f,T*450);
                for(int Ear=0;Ear<2;Ear++)PCM[2*(Start+J)+Ear]+=int16(Value*FMath::Sqrt(.5f*(1+(Ear?Pan:-Pan))));
            }
        }
        Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
        if(auto* Clip=UGameplayStatics::SpawnSound2D(this,Wave))Clip->StopDelayed(.78f);
        if(Test)UE_LOG(LogTemp,Display,TEXT("TRAIL party=%d id=%d range=%.1f pan=%.2f"),int(Party),Cue.Id,Cue.Range,Pan);
    }
}

FVector AValePawn::ClosestScout(FVector Location,int* Index)const{
    FVector Best=Data->Feet;
    if(Index)*Index=0;
    if(Hosting && Camp)for(int I=1;I<CampNet::Seats;I++){
        auto& P=Camp->Players[I];
        if(P.Present && !(DownMask&(1<<I)) && ((FallenScout() && Best==Data->Feet) || FVector::DistSquared(P.Feet,Location)<FVector::DistSquared(Best,Location))){
            Best=P.Feet;if(Index)*Index=I;
        }
    }
    return Best;
}
void AValePawn::FallInSiege(){
    if(FallenScout() || Menu==13)return;
    Health=0;DownMask|=1<<ScoutId;
    Blocking=Pending=Drawing=false;Speed=FVector::ZeroVector;
    if(Visiting && Camp)Camp->Links[0].Send({CampNet::Fallen,WaveNo});
    else if(!(ActiveMask&~DownMask))FinishRun(false);
}
void AValePawn::HitScout(int Id,int Amount,FVector Enemy){
    if(!Camp || !Hosting || !Survival || Id<1 || Id>=CampNet::Seats)return;
    double Now=FPlatformTime::Seconds();
    auto& P=Camp->Players[Id];
    if(!P.Present || P.SafeUntil>Now || (DownMask&(1<<Id)))return;
    P.SafeUntil=Now+.62;
    CampNet::Msg M{CampNet::Hurt};M.Locate(Enemy);M.D=Amount;
    Camp->Links[Id].Send(M);
}

void AValePawn::CampTest(){
    const bool Server=FParse::Param(FCommandLine::Get(),TEXT("ValeLanHost"));
    const auto Now=FPlatformTime::Seconds();
    static double StartAt=Now;
    static double ShowUntil=0;
    auto Picture=[&](const TCHAR* Name){
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Name)),false,false);
    };
#if !UE_BUILD_SHIPPING
    // Four local clients. Each seat reads build, weapon, repair and target from its own file.
    int Seat=-1;
    if(Test && FParse::Value(FCommandLine::Get(),TEXT("Four="),Seat) && Seat>=0 && Seat<4){
        using namespace Vale;
        static double Report=0,Snap=0,NextAct=0,Poll=0,EndAt=0;
        static int Build=0,Weapon=3,Repair=0,Priority=0,Attempt=0,Fired=0,Shots=0,Wave=-1;
        static TArray<FIntVector> Plan;
        FString Prefix=FString::Printf(TEXT("%s/%d"),FParse::Param(FCommandLine::Get(),TEXT("FieldTrial"))?TEXT("FourC"):TEXT("FourB"),Seat);
        if(Now-StartAt>310){
            UE_LOG(LogTemp,Error,TEXT("FOUR timeout phase=%d menu=%d players=%d"),TestPhase,Menu,SiegePlayers);
            FPlatformMisc::RequestExit(false);return;
        }
        if(Server && SiegeId<0){StartRun(2);return;}
        if(!Server && !Visiting){
            if(!TestPhase){Open(11);TestPhase=1;}
            if(Camp && Camp->List.Num() && Camp->List[0].IP==0x7f000001 && Camp->List[0].Challenge==2){
                if(TestPhase==1){Choice=6;Picture(*(Prefix+TEXT("-join.png")));TestPhase++;ShowUntil=Now+.7;}
                if(Now>ShowUntil)VisitCamp(0);
            }
            return;
        }
        if(Server && !TestPhase){HostCamp();Open(14);TestPhase=1;}
        if(Server && TestPhase==1 && SiegePlayers==4 && ActiveMask==15){Open(0);TestPhase=2;}
        if(!Server && (!ReadyLAN || !HaveTimer))return;
        if(Menu==13){
            if(!EndAt){
                UE_LOG(LogTemp,Display,TEXT("FOUR RESULT won=%d heart=%d hp=%.0f attacks=%d wave=%d time=%.1f"),int(Won),HeartHP,Health,Fired,WaveNo,RoundTime);
                if(Visiting)CampAction(Request::Again,FIntVector::ZeroValue,0);
                EndAt=Now+4;
            }
            if(Now>EndAt-2 && Wave!=-2){
                UE_LOG(LogTemp,Display,TEXT("FIELD uses=%d resets=%d"),AidUses,TrapsReset);
                UE_LOG(LogTemp,Display,TEXT("FOUR recap damage=%d kills=%d assists=%d traps=%d repairs=%d built=%d votes=%d"),FortDamage,FortKills,FortAssists,FortTraps,FortRepairs,FortBuilt,RematchMask);
                Picture(*(Prefix+TEXT("-end.png")));Wave=-2;
            }
            if(Now>EndAt)FPlatformMisc::RequestExit(false);
            return;
        }
        if(HostPaused || Menu)return;
        if(Now>Poll){
            Poll=Now+.5;FString Line;
            if(FFileHelper::LoadFileToString(Line,*(FPaths::ProjectSavedDir()/(Prefix+TEXT(".txt"))))){
                TArray<FString> V;Line.ParseIntoArrayWS(V);
                if(V.Num()==4){
                    Build=FCString::Atoi(*V[0]);Weapon=FMath::Clamp(FCString::Atoi(*V[1]),3,7);
                    Repair=FCString::Atoi(*V[2]);Priority=FCString::Atoi(*V[3]);
                }
            }
        }
        FVector Axis=FRotator(0,90*(Seat+3),0).Vector(),Side(-Axis.Y,Axis.X,0);
        auto Cell=[](FVector V){return FIntVector(FMath::FloorToInt32(V.X),FMath::FloorToInt32(V.Y),FMath::FloorToInt32(V.Z));};
        if(Plan.IsEmpty() && Build && !WaveNo){
            for(int Z=0;Z<(Build==1?2:1);Z++)for(int K=-3;K<=3;K++){
                FIntVector Q=Cell(Fort+Axis*4+Side*K);
                for(int I=0;I<3 && At(Q);I++)Q.Z++;
                for(int I=0;I<3 && !At(Q-FIntVector(0,0,1));I++)Q.Z--;
                Q.Z+=Z;Plan.Add(Q);
            }
        }
        int CountAlive=0,Enemy=-1,Placed=0;double Best=1e6,Nearest=999;
        for(auto Q:Plan)if(At(Q)==(Build==2?Spikes:Brick))Placed++;
        for(int I=38;I<=43 && Herd.IsValidIndex(I);I++){
            auto& T=Herd[I];if(T.Pos.Z<0 || T.Health<=0 || T.Rising>0)continue;
            CountAlive++;double D=FVector::Dist(T.Pos,Data->Feet);Nearest=FMath::Min(Nearest,D);
            double Rank=Priority==2?-T.Health+.01*D:Priority==1?FVector::Dist(T.Pos,Fort):D;
            if(Rank<Best){Best=Rank;Enemy=I;}
        }
        if(Now>Report || Wave!=WaveNo){
            UE_LOG(LogTemp,Display,TEXT("FOUR seat=%d scout=%d players=%d wave=%d time=%.1f heart=%d patches=%d hp=%.0f down=%d built=%d/%d enemies=%d near=%.1f attacks=%d gear=%d breach=%d dist=%.1f pos=%.1f,%.1f,%.1f"),Seat,ScoutId,SiegePlayers,WaveNo,RoundTime,HeartHP,Patches,Health,DownMask,Placed,Plan.Num(),CountAlive,Nearest,Fired,Weapon,BreachKind,FVector::Dist(Fort,Data->Feet),Data->Feet.X,Data->Feet.Y,Data->Feet.Z);
            if(Herd.IsValidIndex(42) && Herd[42].Pos.Z>=0 && Herd[42].Scout())
                UE_LOG(LogTemp,Display,TEXT("FOUR scout hp=%d limit=%d"),Herd[42].Health,Herd[42].MaxHealth());
            Report=Now+2;
        }
        if(Now>Snap || Wave!=WaveNo){
            Picture(*FString::Printf(TEXT("%s-%02d.png"),*Prefix,Shots++));Snap=Now+7;Wave=WaveNo;
        }
        if(FallenScout())return;
        float Dt=FMath::Min(.05f,GetWorld()->GetDeltaSeconds());FVector Goal=Fort+Axis*1.6;
        if(WaveNo && Enemy>=0 && Weapon!=Bow && !Repair && Nearest<7)Goal=Herd[Enemy].Pos;
        FVector Gap=Goal-Data->Feet;
        Move(Dt,Gap.Size2D()>(WaveNo && Enemy>=0?1.:.3)?Gap.GetSafeNormal2D()*3.8:FVector::ZeroVector,false);
        FVector Eye=Data->Feet+FVector(0,0,1.61);
        if(!WaveNo && Attempt<Plan.Num()){
            FIntVector Q=Plan[Attempt];Data->Look=(FVector(Q)+FVector(.5)-Eye).Rotation();
            if(Now>=NextAct){
                NextAct=Now+.65;Attempt++;Equipped=false;Data->UsingMachines=Build==2;
                Data->MachineSlot=9;Data->Slot=0;Adjacent=Q;Aiming=true;Use(true);
            }
        }else{
            Equipped=true;Gear=Weapon;Data->Look=FRotator(-12,Axis.Rotation().Yaw,0);
            if(FParse::Param(FCommandLine::Get(),TEXT("FieldTrial")) && Seat==3 && Repair && WaveNo && AidWait<=0 && Now>NextAct){
                bool Needed=!BrokenTraps.IsEmpty();
                for(int I=0;I<8;I++)if((ActiveMask&(1<<I)) && !(DownMask&(1<<I)) && ScoutHP[I]<=91)Needed=true;
                if(Needed && HeartHP>=90){FieldAid(ScoutId);NextAct=Now+.45;}
            }
            if(Repair && HeartHP<90 && RepairWait<=0 && Patches && Now>NextAct){
                MendHeart(Data->Feet);NextAct=Now+.4;UE_LOG(LogTemp,Display,TEXT("FOUR repair request hp=%d"),HeartHP);
            }
            if(WaveNo && Enemy>=0){
                auto& T=Herd[Enemy];FVector AimAt=T.Pos+FVector(0,0,.85*T.Scale);double D=FVector::Dist(Eye,AimAt);
                if(Server && Weapon==Bow)AimAt.Z+=6*FMath::Square(D/46.);
                Data->Look=(AimAt-Eye).Rotation();
                if(Now>=NextAct && D<(Weapon==Bow?36.:Weapon==Lance?6.:3.6)){
                    if(Weapon==Bow){Charge=1;Shoot();}else ToolAction();
                    Fired++;NextAct=Now+(Weapon==Hammer?1.2:Weapon==Bow?1.:Weapon==Blade?.53:.6);
                }
            }
        }
        return;
    }
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeCoop"))){
        const bool Wipe=FParse::Param(FCommandLine::Get(),TEXT("ValeWipe"));
        // The construction flag must reach guests joining after placement.
        const FIntVector SightProbe(FMath::FloorToInt32(Fort.X)+3,FMath::FloorToInt32(Fort.Y),FMath::FloorToInt32(Fort.Z)+4);
        if(Now-StartAt>65){UE_LOG(LogTemp,Error,TEXT("CAMP timeout phase=%d menu=%d wave=%d players=%d %s"),TestPhase,Menu,WaveNo,SiegePlayers,*CampStatus);FPlatformMisc::RequestExit(false);return;}
        if(Server){
            if(SiegeId<0){StartRun(1);return;}
            if(!TestPhase){
                bool Ok=true;
                auto& SampleEnemy=Herd[38];
                int OldHP=SampleEnemy.Health;
                for(int N=1;N<=8;N++){
                    SampleEnemy.Health=SampleEnemy.MaxHealth()/2;
                    double Fraction=double(SampleEnemy.Health)/SampleEnemy.MaxHealth();
                    UpdateTeam(N,(1<<N)-1);
                    Ok &= FMath::Abs(SampleEnemy.Health-Fraction*SampleEnemy.MaxHealth())<=.5;
                    Ok &= Herd[38].MaxHealth()==Herd[38].BaseHealth()*(100+35*FMath::Min(N-1,3))/100;
                }
                UE_LOG(LogTemp,Display,TEXT("CAMP scale=%d"),int(Ok));
                Change(SightProbe,Vale::Brick,true);
                UpdateTeam(1,1);SampleEnemy.Health=OldHP;Grace=60;RoundTime=45;HostCamp();TestPhase=1;
            }else if(TestPhase==1 && SiegePlayers==2){Open(14);ShowUntil=Now+1.2;TestPhase++;}
            else if(TestPhase==2 && Now>ShowUntil){Open(0);HitHeart(35);RoundTime=2.5;TestPhase++;}
            else if(TestPhase==3 && WaveNo==1){
                Health=70;Recovery=8;
                for(int Offset:{1,2,3,14}){
                    FIntVector Q=SightProbe+FIntVector(0,Offset,0);
                    Change(Q,Vale::Spikes,true);BrokenTraps.Add(Q);
                }
                Picture(TEXT("LetsGo.png"));TestPhase++;
            }
            else if(TestPhase==4 && DownMask==2){
                FieldAid(0); // Shared cooldown must reject a second pulse.
                bool Ok=AidUses==1 && TrapsReset==2 && Health==90 && Patches==2 &&
                    BrokenTraps.Contains(SightProbe+FIntVector(0,3,0)) && BrokenTraps.Contains(SightProbe+FIntVector(0,14,0));
                UE_LOG(LogTemp,Display,TEXT("CAMP teammate down support=%d"),int(Ok));ShowUntil=Now+.7;TestPhase++;
            }
            else if(TestPhase==5 && Now>ShowUntil){if(Wipe){FallInSiege();TestPhase=7;}else{RoundTime=0;TestPhase++;}}
            else if(TestPhase==6 && WaveNo==2 && RallyTime<.25){RoundTime=0;TestPhase++;}
            else if(TestPhase==7 && Menu==13){UE_LOG(LogTemp,Display,TEXT("CAMP host won=%d"),int(Won));ShowUntil=Now+2;TestPhase++;}
            else if(TestPhase==8 && Now>ShowUntil)FPlatformMisc::RequestExit(false);
        }else if(!Visiting){
            if(!TestPhase){CampScreen();TestPhase=1;}
            if(Camp && Camp->List.Num()){
                if(TestPhase==1){Choice=1;Picture(TEXT("CoopList.png"));TestPhase=2;ShowUntil=Now+.5;}
                if(Now>ShowUntil)VisitCamp(0);
            }
        }else if(ReadyLAN && HaveTimer){
            static bool Paused=false;
            Paused|=HostPaused;
            if(!TestPhase && WaveNo==0 && HeartHP<80 && !HostPaused)MendHeart(Data->Feet);
            if(!TestPhase && WaveNo==1 && RallyTime>.8f && Health==100 && !AidUses){Health=69;Recovery=8;}
            if(!TestPhase && WaveNo==1 && RallyTime<.95f && Health==69 && !AidUses)FieldAid(ScoutId);
            if(!TestPhase && WaveNo==1 && RallyTime<.6){
                UE_LOG(LogTemp,Display,TEXT("CAMP aid=%d"),int(AidUses==1 && Health==89 && AidWait>0));
                UE_LOG(LogTemp,Display,TEXT("CAMP sight=%d"),int(FortSight && FortPieces.Contains(SightProbe) && At(SightProbe)==Vale::Brick));
                UE_LOG(LogTemp,Display,TEXT("CAMP repaired=%d hp=%d"),int(HeartHP==90),HeartHP);FallInSiege();TestPhase++;
            }
            else if(TestPhase==1 && WaveNo==1 && FallenScout() && !Menu && RallyTime<.27f){
                static bool Captured=false;
                if(!Captured){Picture(TEXT("CoopSpectator.png"));Captured=true;}
            }else if(Wipe && Menu==13 && !Won && TestPhase==1){
                UE_LOG(LogTemp,Display,TEXT("CAMP guest team defeat"));ShowUntil=Now+.6;TestPhase=3;
            }else if(TestPhase==1 && WaveNo==2 && !FallenScout() && Health>0){
                UE_LOG(LogTemp,Display,TEXT("CAMP revived pause=%d trial=%d players=%d"),int(Paused),SiegeId,SiegePlayers);
                Picture(TEXT("CoopRevive.png"));TestPhase++;
            }else if(TestPhase==2 && Menu==13 && Won){Picture(TEXT("CoopWin.png"));UE_LOG(LogTemp,Display,TEXT("CAMP guest won"));TestPhase++;ShowUntil=Now+.6;}
            else if(TestPhase==3 && Now>ShowUntil)FPlatformMisc::RequestExit(false);
        }
        return;
    }
    FIntVector Marker(37,66,22),GuestBlock(38,66,22);
    if(Now-StartAt>95){UE_LOG(LogTemp,Error,TEXT("CAMP timeout %s"),*CampStatus);FPlatformMisc::RequestExit(false);return;}
    if(Server){
        if(!TestPhase){
            Data->Feet=FVector(37.5,64.5,22.001);Data->Flying=true;Change(GuestBlock,Vale::Air);Change(Marker,Vale::Gold);HostCamp();
            UE_LOG(LogTemp,Display,TEXT("CAMP host=%d"),Hosting);TestPhase++;
        }
        if(TestPhase==1 && Camp && Camp->Players[1].Present){
            if(At(GuestBlock)==Vale::Brick){
                UE_LOG(LogTemp,Display,TEXT("CAMP host received guest block"));
                Change(Marker,Vale::Mint);TestPhase++;
                Picture(TEXT("CampHost.png"));
                for(int I=0;I<Data->Towns.Num();I++){
                    RouteType[I]=I==0?3:1;
                    PatrolSite[I]=FMath::Lerp(FVector(Data->Towns[I]),Data->Feet,.56);
                }
                TVMap(true);
                Survival=true;Data->Wood=34;
                Camp->Players[1].SafeUntil=0;ShowUntil=Now+.8;
            }
        }
        if(TestPhase>=2 && Camp && Camp->Players[1].Present){
            // Exercise the normal snapshot path with a nearby alerted patrol.
            RouteType[0]=3;PartyFlags[0]=3;PatrolSite[0]=Data->Feet+FVector(12,0,0);
            auto& Sample=Herd[53];
            Sample.Pos=PatrolSite[0];Sample.Kind=19;Sample.Variant=200;Sample.KitTier=6;Sample.Crowned=true;Sample.Health=Sample.MaxHealth();
        }
        if(TestPhase==2 && Camp && Now>ShowUntil && Camp->Players[1].Present){
            int Victim=0;ClosestScout(Camp->Players[1].Feet,&Victim);
            UE_LOG(LogTemp,Display,TEXT("CAMP nearest=%d"),Victim);
            HitScout(1,15,Data->Feet);TestPhase++;
        }
        if(TestPhase>=2 && Camp && !Camp->Players[1].Present){
            UE_LOG(LogTemp,Display,TEXT("CAMP guest left pass=%d"),At(GuestBlock)==Vale::Brick);
            FPlatformMisc::RequestExit(false);
        }
    }else if(!Visiting){
        if(!TestPhase){Open(11);TestPhase++;}
        if(Camp && Camp->List.Num()){
            if(TestPhase==1){Choice=6;Picture(TEXT("CampList.png"));TestPhase++;ShowUntil=Now+.6;}
            if(Now>ShowUntil){UE_LOG(LogTemp,Display,TEXT("CAMP discovered"));VisitCamp(0);}
        }
    }else if(ReadyLAN && Camp && Camp->Players[0].Present){
        if(!TestPhase){
            UE_LOG(LogTemp,Display,TEXT("CAMP guest snapshot=%d seed=%d"),At(Marker)==Vale::Gold,WorldSeed);
            Data->Flying=true;CampAction(Request::Edit,GuestBlock,Vale::Brick);TestPhase++;
        }
        if(TestPhase==1 && At(Marker)==Vale::Mint && At(GuestBlock)==Vale::Brick){
            Data->Look=(Camp->Players[0].Feet-Data->Feet-FVector(0,0,.6)).Rotation();
            ShowUntil=Now+1.;TestPhase++;
        }
        if(TestPhase==2 && Now>ShowUntil && Health<100 && Data->Wood==34){
            UE_LOG(LogTemp,Display,TEXT("CAMP equipment pass=%d"),int(Herd.IsValidIndex(53) && Herd[53].Scout() && Herd[53].KitTier==6 && Herd[53].Crowned && Herd[53].Health==88));
            UE_LOG(LogTemp,Display,TEXT("TRAIL guest both=%d"),int(Tracks[0].Id==0 && Tracks[0].Crown && Tracks[0].Alerted && Tracks[1].Id==0));
            Picture(TEXT("CampGuest.png"));TestPhase++;ShowUntil=Now+.6;
            UE_LOG(LogTemp,Display,TEXT("CAMP guest updates combat supplies pass=1"));
        }
        if(TestPhase==3 && Now>ShowUntil){CampScreen();TestPhase++;ShowUntil=Now+.35;}
        if(TestPhase==4 && Now>ShowUntil){Picture(TEXT("CampRoster.png"));TestPhase++;ShowUntil=Now+.35;}
        if(TestPhase==5 && Now>ShowUntil)FPlatformMisc::RequestExit(false);
    }
}


// Publish one small bitmap for the local encoder only. The game viewport stays clear.
void AValePawn::TVMap(bool Preview){
    double Now=FPlatformTime::Seconds();
    if(!Preview && Now<NextMap)return;
    NextMap=Now+.2;
    constexpr int W=272,H=306;
    constexpr uint32 Pine=0x0c2525,GoldInk=0xffc85b,Cream=0xfff1ce,Aqua=0x74f9df,RedInk=0xff694b;
    TArray<uint8> Image;Image.SetNumZeroed(54+W*H*3);
    auto Put=[&](int Offset,int Val){FMemory::Memcpy(Image.GetData()+Offset,&Val,4);};
    Image[0]='B';Image[1]='M';Put(2,Image.Num());Put(10,54);Put(14,40);Put(18,W);Put(22,H);Put(26,1+(24<<16));
    auto Box=[&](int X,int Y,int A,int B,uint32 RGB){
        for(int V=FMath::Max(Y,0);V<FMath::Min(Y+B,H);V++)
            for(int U=FMath::Max(X,0);U<FMath::Min(X+A,W);U++){
                int K=54+3*((H-1-V)*W+U);Image[K]=RGB;Image[K+1]=RGB>>8;Image[K+2]=RGB>>16;
            }
    };
    auto Print=[&](int X,int Y,const char* Text,uint32 RGB,int Zoom=2){
        static const char* Alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        static const int Glyphs[]={075557,026227,071747,071717,055711,074717,074757,071122,075757,075717,
            025755,065656,074447,065556,074647,074644,074557,055755,072227,011157,055655,044447,057755,057775,075557,075744,075573,065655,074717,072222,055557,055552,055775,055255,055222,071247};
        while(*Text){
            const char* Letter=std::strchr(Alphabet,*Text++);
            if(Letter)for(int I=0;I<15;I++)if(Glyphs[Letter-Alphabet]&(1<<(14-I)))Box(X+(I%3)*Zoom,Y+(I/3)*Zoom,Zoom,Zoom,RGB);
            X+=Zoom*4;
        }
    };
    Box(0,0,W,H,Pine);Box(0,0,W,3,GoldInk);
    Print(13,14,"PARTY MAP",Cream,3);Print(232,16,"N",Aqua);Box(250,13,2,14,Aqua);Box(247,16,8,3,Aqua);
    FVector2D Min(Data->Feet.X,Data->Feet.Y),Max=Min;
    auto Include=[&](FVector V){Min.X=FMath::Min(Min.X,V.X);Min.Y=FMath::Min(Min.Y,V.Y);Max.X=FMath::Max(Max.X,V.X);Max.Y=FMath::Max(Max.Y,V.Y);};
    for(int I=0;I<Data->Towns.Num();I++){
        Include(FVector(Data->Towns[I]));if(RouteType[I])Include(PatrolSite[I]);
    }
    if(Camp)for(auto& P:Camp->Players)if(P.Present)Include(P.Feet);
    FVector2D Mid=(Min+Max)*.5;
    double Unit=FMath::Max3(1.,(Max.X-Min.X)/220.,(Max.Y-Min.Y)/190.);
    auto XY=[&](FVector V){return FIntPoint(136+FMath::RoundToInt((V.X-Mid.X)/Unit),150+FMath::RoundToInt((V.Y-Mid.Y)/Unit));};
    for(int Y=40;Y<260;Y+=4)for(int X=12;X<260;X+=4){
        int U=FMath::FloorToInt(Mid.X+(X-136)*Unit),V=FMath::FloorToInt(Mid.Y+(Y-150)*Unit);
        uint32 Hue=0x122f32;
        if(Vale::In({U,V,0})){
            int Z=Vale::Height-1;while(Z>0 && !Cells[Vale::Index(U,V,Z)])Z--;
            int B=Cells[Vale::Index(U,V,Z)];
            Hue=B==Vale::Water?0x19556b:Z>32?0x537467:Z>24?0x376351:Z>18?0x285444:0x20453c;
        }
        Box(X,Y,4,4,Hue);
    }
    for(int I=0;I<Data->Towns.Num();I++){
        auto Town=XY(FVector(Data->Towns[I]));
        static constexpr uint32 Hues[]={0xff9461,0x71caff,0x93e77b,0xc3a6ff};
        auto Color=Hues[I];
        Box(Town.X-7,Town.Y-6,15,14,Pine);
        Box(Town.X-5,Town.Y-2,11,8,Color);
        for(int J=-1;J<=1;J++)Box(Town.X+J*4-1,Town.Y-5,3,4,Color);
        Box(Town.X-1,Town.Y+2,3,4,Pine);
        if(RouteType[I]){
            auto Mark=XY(PatrolSite[I]);
            int Steps=FMath::Max(1,int((Mark-Town).Size()/6));
            for(int J=1;J<Steps;J++)Box(Town.X+(Mark.X-Town.X)*J/Steps,Town.Y+(Mark.Y-Town.Y)*J/Steps,2,2,RedInk);
            for(int J=-7;J<=7;J++)Box(Mark.X-7+FMath::Abs(J),Mark.Y+J,15-2*FMath::Abs(J),1,RedInk);
            Box(Mark.X-2,Mark.Y-2,5,5,RouteType[I]==3?GoldInk:Pine);
        }
    }
    TArray<FIntPoint> Used;
    for(int I=0;I<CampNet::Seats;I++){
        if(I!=ScoutId && (!Camp || !Camp->Players[I].Present))continue;
        auto Pos=XY(I==ScoutId?Data->Feet:Camp->Players[I].Feet);
        FIntPoint Pad=Pos;
        for(int J=0;J<8 && Used.ContainsByPredicate([&](auto V){return (Pad-V).Size()<18;});J++){
            Pad.X=Pos.X+(Pos.X>136?-1:1)*19*((J+1)%4);
            Pad.Y=Pos.Y+(Pos.Y>150?-1:1)*19*((J+1)/4);
        }
        Used.Add(Pad);
        Box(Pad.X-9,Pad.Y-9,19,19,Pine);
        Box(Pad.X-7,Pad.Y-7,15,15,I?Aqua:GoldInk);
        char Label[]={char('1'+I),0};Print(Pad.X-3,Pad.Y-5,Label,Pine);
    }
    Print(14,277,"HOST",GoldInk);Print(67,277,"SCOUTS",Aqua);Print(134,277,"CITY",Cream);Print(190,277,"HUNTERS",RedInk);
    FString File=Preview?FPaths::ProjectSavedDir()/TEXT("PartyPreview.bmp"):
        FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"))/TEXT("MilesWorld/AppleTV")/FString::Printf(TEXT("party-%u.bmp"),FPlatformProcess::GetCurrentProcessId());
    FString Temp=File+TEXT(".tmp");
    if(FFileHelper::SaveArrayToFile(Image,*Temp)){
        auto Dest=FPaths::ConvertRelativePathToFull(File),Source=FPaths::ConvertRelativePathToFull(Temp);
        ::MoveFileExW(*Source,*Dest,MOVEFILE_REPLACE_EXISTING);
    }
}
