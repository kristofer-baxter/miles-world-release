#include "Vale.h"

bool AValePawn::Pointer(APlayerController* PC,float& X,float& Y) const
{
    if(!PadActive)return PC->GetMousePosition(X,Y);
    if(!PadFocus)return false;
    int W,H;PC->GetViewportSize(W,H);
    Vale::Layout L(W,H);
    X=L.CX+PadPoint.X*L.S;Y=L.Top+PadPoint.Y*L.S;
    return true;
}

void AValePawn::ReadPad(APlayerController* PC,float Dt)
{
    PadPress.Reset();PadHold.Reset();
    auto Tap=[PC](FKey K){return PC->WasInputKeyJustPressed(K);};
    auto HeldKey=[PC](FKey K){return PC->IsInputKeyDown(K);};
    auto Stick=[PC](FKey X,FKey Y){
        FVector2D V(PC->GetInputAnalogKeyState(X),PC->GetInputAnalogKeyState(Y));
        double A=FMath::Clamp((V.Size()-.18)/.82,0.,1.);
        return V.GetSafeNormal()*A;
    };
    PadMove=Stick(EKeys::Gamepad_LeftX,EKeys::Gamepad_LeftY);
    PadLook=Stick(EKeys::Gamepad_RightX,EKeys::Gamepad_RightY);
    PadLook*=.32+.68*PadLook.Size();
    const FKey A=EKeys::Gamepad_FaceButton_Right,B=EKeys::Gamepad_FaceButton_Bottom,
        X=EKeys::Gamepad_FaceButton_Top,Y=EKeys::Gamepad_FaceButton_Left,
        L=EKeys::Gamepad_LeftShoulder,R=EKeys::Gamepad_RightShoulder,
        ZL=EKeys::Gamepad_LeftTrigger,ZR=EKeys::Gamepad_RightTrigger,
        Plus=EKeys::Gamepad_Special_Right,Minus=EKeys::Gamepad_Special_Left,
        LS=EKeys::Gamepad_LeftThumbstick,RS=EKeys::Gamepad_RightThumbstick,
        U=EKeys::Gamepad_DPad_Up,D=EKeys::Gamepad_DPad_Down,
        Left=EKeys::Gamepad_DPad_Left,Right=EKeys::Gamepad_DPad_Right;
    float MX=0,MY=0;
    if(PC->GetMousePosition(MX,MY)){
        FVector2D Now(MX,MY);
        if(Menu && PadPage==Menu && (Now-LastPointer).SizeSquared()>4)PadActive=false;
        LastPointer=Now;
    }
    PC->GetInputMouseDelta(MX,MY);
    if(FMath::Abs(MX)+FMath::Abs(MY)>.1 || Tap(EKeys::LeftMouseButton) || Tap(EKeys::Escape) ||
       Tap(EKeys::T)||Tap(EKeys::Tab)||Tap(EKeys::F6)||Tap(EKeys::Enter)||Tap(EKeys::W)||Tap(EKeys::Up)||Tap(EKeys::Down))PadActive=false;
    for(auto K:{A,B,X,Y,L,R,ZL,ZR,Plus,Minus,LS,RS,U,D,Left,Right})if(Tap(K))PadActive=true;
    if(!PadMove.IsNearlyZero() || !PadLook.IsNearlyZero())PadActive=true;
    if(PadPage!=Menu){
        PadPage=Menu;PadIndex=0;RepeatIn=0;
        PadFocus=Menu && Menu!=5 && Menu!=3 && Menu!=10 && Menu<11;
        PadPoint=Menu==1?FVector2D(-256,124):Menu==3?FVector2D(300,235):
            Menu==4?FVector2D(-300,77):Menu==9?FVector2D(-300,140):
            Menu==10?FVector2D(0,75):FVector2D(0,105);
    }
    if(!PadActive)return;
    auto Bind=[&](FKey Button,FKey Key){
        if(Tap(Button))PadPress.AddUnique(Key);
        if(HeldKey(Button))PadHold.AddUnique(Key);
    };
    if(!Menu){
        Bind(Plus,EKeys::Escape);Bind(Minus,EKeys::H);
        Bind(A,EKeys::X);Bind(B,EKeys::SpaceBar);Bind(Y,EKeys::Tab);
        Bind(X,Data->Flying?EKeys::LeftControl:EKeys::V);
        Bind(LS,EKeys::LeftShift);Bind(RS,EKeys::MiddleMouseButton);
        if(Partner<0 || Help || Visiting)Bind(L,EKeys::MouseScrollUp);
        Bind(R,EKeys::MouseScrollDown);
        Bind(ZR,EKeys::LeftMouseButton);
        Bind(ZL,Equipped && !CubeMode?EKeys::R:EKeys::RightMouseButton);
        Bind(U,EKeys::E);Bind(Left,EKeys::F6);Bind(D,EKeys::O);Bind(Right,Survival?EKeys::C:EKeys::I);
        if(Help && Partner>=0 && !Visiting && Tap(RS)){
            PadPress.Reset();PadHold.Reset();Help=false;
            PadPress.Add(EKeys::T);
        }else if(Help){
            if(Tap(U)||Tap(D)||Tap(Left)||Tap(Right)||Tap(A)||Tap(X)||Tap(Y)||Tap(B)||Tap(L)||Tap(R)){
                PadPress.Reset();PadHold.Reset();Help=false;
                if(Tap(U))PadPress.Add(EKeys::F);
                if(Tap(D))PadPress.Add(EKeys::Home);
                if(Tap(Left))PadPress.Add(EKeys::K);
                if(Tap(Right))PadPress.Add(EKeys::I);
                if(Tap(A))PadPress.Add(EKeys::Enter);
                if(Tap(X))PadPress.Add(EKeys::Y);
                if(Tap(Y) && Partner>=0)Requested=-2;
                if(Tap(L))PadPress.Add(EKeys::J);
                if(Tap(R))PadPress.Add(EKeys::U);
            }
        }
        return;
    }
    Bind(B,EKeys::Escape);Bind(Plus,EKeys::Escape);
    if(Menu==1 || Menu==10 || Menu==16)Bind(Y,EKeys::Tab);
    bool List=Menu==5 || Menu==3 || Menu>=10;
    int DX=Tap(Right)-Tap(Left),DY=Tap(D)-Tap(U);
    RepeatIn-=Dt;
    if(PadMove.Size()<.48)RepeatIn=0;
    else if(RepeatIn<=0){
        if(FMath::Abs(PadMove.X)>FMath::Abs(PadMove.Y))DX=PadMove.X>0?1:-1;
        else DY=PadMove.Y>0?-1:1;
        RepeatIn=.23f;
    }
    if(Menu==9){
        PadFocus=false;
        if(DY)PadPress.Add(DY>0?EKeys::Down:EKeys::Up);
        if(DX && !GuidePage && Data->Collection.IsValidIndex(Data->Chosen)){
            const FKey Slots[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
            PadPress.Add(Slots[(Data->Lessons.FindRef(Data->Collection[Data->Chosen])+4+DX)%4]);
        }
        Bind(ZL,EKeys::LeftBracket);Bind(ZR,EKeys::RightBracket);
        Bind(RS,EKeys::T);
        Bind(A,EKeys::Enter);Bind(X,EKeys::F);Bind(Y,EKeys::B);
        Bind(R,EKeys::L);Bind(L,EKeys::Z);Bind(Minus,EKeys::H);
        return;
    }
    if(List){
        if(Menu==3){Bind(X,EKeys::R);Bind(Y,EKeys::D);Bind(R,EKeys::Insert);}
        if((Menu==3 || Menu==10 || Menu==11 || Menu==15 || Menu==16) && DX)PadPress.Add(DX>0?EKeys::Right:EKeys::Left);
        if(DY){PadFocus=false;PadPress.Add(DY>0?EKeys::Down:EKeys::Up);}
        if(Tap(A))PadPress.Add(EKeys::Enter);
        return;
    }
    Bind(A,EKeys::LeftMouseButton);Bind(Y,EKeys::RightMouseButton);
    if(Menu==1){
        // Three block rows, the practice target, then the assigned hotbar.
        if(PadIndex==36 && DY)PadIndex=DY>0?27:18;
        else if((PadIndex>=18 && PadIndex<27 && DY>0) || (PadIndex>=27 && PadIndex<36 && DY<0))PadIndex=36;
        else if(PadIndex!=36)PadIndex=(PadIndex+DX+9*DY+36)%36;
        if(DX||DY)PadPoint=PadIndex==36?FVector2D(-208,313):FVector2D(-256+64*(PadIndex%9),PadIndex<27?124+64*(PadIndex/9):386);
        Data->Slot=(Data->Slot+9+Tap(R)-Tap(L))%9;
    }else if(Menu==6 || Menu==8){
        int N=Menu==6?4:6;
        PadIndex=(PadIndex+N+DY)%N;
        if(DY)PadPoint=FVector2D(0,PadIndex==5?449:109+70*PadIndex);
    }else if(Menu==4){
        PadIndex=(PadIndex+DY+Vale::Plans)%Vale::Plans;
        if(DY)PadPoint=FVector2D(-300,76+27*PadIndex);
        Bind(X,EKeys::Enter);
    }else if(Menu==7){
        if(Tap(X))InputLine=TEXT("What is your job?");
        if(Tap(Y))InputLine=TEXT("How can I help?");
        Bind(R,EKeys::Enter);
    }
    PadPoint+=FVector2D(PadLook.X,-PadLook.Y)*Dt*765;
    PadPoint.X=FMath::Clamp(PadPoint.X,-510.,510.);
    PadPoint.Y=FMath::Clamp(PadPoint.Y,-15.,505.);
}
