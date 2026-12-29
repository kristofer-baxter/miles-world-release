#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AValePawn::Quality(bool High)
{
    Rich=High && Surface;
    if(!Test)
    {
        GConfig->SetBool(TEXT("MilesWorld"),TEXT("HighGraphics"),Rich,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
    }
    auto Set=[](const TCHAR* Key,int Value)
    {
        if(auto* Var=IConsoleManager::Get().FindConsoleVariable(Key))
            if(!(Var->GetFlags() & ECVF_ReadOnly))Var->Set(Value,ECVF_SetByGameOverride);
    };
    Set(TEXT("r.AntiAliasingMethod"),Rich?2:1);
    Set(TEXT("r.SSR.Quality"),Rich?4:1);
    Set(TEXT("r.SSGI.Quality"),2);
    Set(TEXT("r.ContactShadows"),Rich?1:0);
    Set(TEXT("r.Shadow.MaxCSMResolution"),Rich?3072:1536);
    Set(TEXT("r.VolumetricFog"),Rich?1:0);
    auto& Post=Cam->PostProcessSettings;
    Post.bOverride_DynamicGlobalIlluminationMethod=true;
    Post.DynamicGlobalIlluminationMethod=Rich?EDynamicGlobalIlluminationMethod::ScreenSpace:EDynamicGlobalIlluminationMethod::None;
    Post.bOverride_ScreenSpaceReflectionIntensity=true;
    Post.ScreenSpaceReflectionIntensity=Rich?95:30;
    Post.bOverride_ScreenSpaceReflectionQuality=true;
    Post.ScreenSpaceReflectionQuality=Rich?90:30;
    Post.bOverride_AmbientOcclusionIntensity=true;
    Post.AmbientOcclusionIntensity=Rich?1.f:.58f;
    Post.bOverride_AmbientOcclusionRadius=true;
    Post.AmbientOcclusionRadius=Rich?94.f:70.f;
    Post.bOverride_ColorContrast=true;
    Post.ColorContrast=FVector4(1,1,1,Rich?1.045:1.);
    Post.bOverride_ColorSaturation=true;
    Post.ColorSaturation=FVector4(1,1,1,Rich?1.12:1.);
    Post.bOverride_ColorGainShadows=true;
    Post.ColorGainShadows=Rich?FVector4(.87,1.01,1.18,1.08):FVector4(1,1,1,1);
    Post.bOverride_ColorGainHighlights=true;
    Post.ColorGainHighlights=Rich?FVector4(1.07,1.02,.93,1.):FVector4(1,1,1,1);
    Post.bOverride_ColorGamma=true;
    Post.ColorGamma=Rich?FVector4(.99,1.01,1.035,1.):FVector4(1,1,1,1);
    Post.BloomIntensity=Rich?.24f:.085f;
    Post.bOverride_BloomThreshold=Rich;
    Post.BloomThreshold=1.1f;
    Post.bOverride_MotionBlurAmount=true;
    Post.MotionBlurAmount=Rich?.105f:0.f;
    Post.bOverride_MotionBlurMax=Rich;
    Post.MotionBlurMax=.65f;
    Post.bOverride_FilmShoulder=Rich;
    Post.FilmShoulder=.34f;
    Post.bOverride_FilmToe=Rich;
    Post.FilmToe=.51f;
    Post.bOverride_LensFlareIntensity=true;
    Post.LensFlareIntensity=0;
    Sunlight->SetAtmosphereSunDiskColorScale(FLinearColor(.0035f,.0032f,.0028f));
    Post.AutoExposureBias=Rich?-.59f:-.6f;
    Sunlight->SetDynamicShadowDistanceMovableLight(Rich?13200:9500);
    Sunlight->SetDynamicShadowCascades(Rich?4:2);
    Sunlight->SetEnableLightShaftBloom(false);
    Sunlight->SetCascadeDistributionExponent(Rich?2.65f:3.f);
    Sunlight->SetCascadeTransitionFraction(Rich?.18f:.1f);
    Sunlight->SetShadowBias(Rich?.34f:.5f);
    Sunlight->ContactShadowLength=Rich?.052f:0;
    Sunlight->MarkRenderStateDirty();
    Mist->SetVolumetricFog(Rich);
    Mist->SetFogDensity(Rich?.036f:.023f);
    Mist->SetFogHeightFalloff(Rich?.18f:.28f);
    Mist->SetVolumetricFogExtinctionScale(Rich?1.42f:1.f);
    Mist->SetVolumetricFogStartDistance(Rich?590:0);
    Mist->SetVolumetricFogNearFadeInDistance(Rich?550:0);
    Mist->SetVolumetricFogScatteringDistribution(.50f);
    Mist->SetVolumetricFogDistance(13200);
    Sunlight->SetVolumetricScatteringIntensity(Rich?1.05f:.5f);
    Sunlight->SetLightSourceAngle(1.25f);
    Mist->SetStartDistance(Rich?650:850);
    Lighting();
    for(int I=0;I<Chunks.Num();I++)if(Chunks[I] && Detail[I]==2)
    {
        Chunks[I]->SetMaterial(0,Rich?Surface.Get():Land.Get());
        Chunks[I]->SetMaterial(1,Ripples?Ripples.Get():Lake.Get());
    }
    if(Ripples)Ripples->SetScalarParameterValue(TEXT("Motion"),Rich?1.f:.4f);
    LampTimer=0;
    Tell(Rich?TEXT("High graphics"):TEXT("Standard graphics"));
    if(Test)UE_LOG(LogTemp,Display,TEXT("GRAPHICS high=%d material=%d"),Rich,Surface!=nullptr);
}

void AValePawn::Lanterns(float Dt)
{
    DetailTick();
    ShowCracks();
    WaterTick(Menu?0:Dt);
    LampTimer-=Dt;
    if(LampTimer>0)return;
    LampTimer=Rotors.Num()?.05f:.42f;
    TArray<FVector> Nearby;
    FVector Eye=Data->Feet*100;
    if(Rich)for(auto Cell:Lamps)
    {
        FVector Location=FVector(Cell)*100+FVector(50);
        if(const auto* Motor=RotorOwners.Find(Cell)){
            auto Load=*Motor+Vale::MachineAxes[Data->Machines.FindRef(*Motor)%6];
            if(auto* Wheel=Rotors.FindRef(Load).Get())
                Location=Wheel->GetComponentTransform().TransformPosition(FVector(Cell-Load)*100);
        }
        if(FVector::DistSquared(Eye,Location)<FMath::Square(4500.) && At(Cell)==Vale::Lantern)Nearby.Add(Location);
    }
    if(Rich)for(auto Cell:Lit)if(At(Cell)==Vale::Beacon){
        FVector Location=FVector(Cell)*100+FVector(50);
        if(FVector::DistSquared(Eye,Location)<FMath::Square(4500.))Nearby.Add(Location);
    }
    Nearby.Sort([Eye](FVector A,FVector B){return FVector::DistSquared(A,Eye)<FVector::DistSquared(B,Eye);});
    int Count=FMath::Min(10,Nearby.Num());
    // Fade up the lamps through twilight without raising global exposure.
    float Dusk=FMath::SmoothStep(5.f,7.f,FMath::Abs(Data->Hour-12.f));
    while(Glow.Num()<Count)
    {
        auto* Light=NewObject<UPointLightComponent>(this);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetLightColor(FLinearColor(1,.45f,.12f));
        Light->SetIntensity(2100);
        Light->SetVolumetricScatteringIntensity(.38f);
        Light->SetAttenuationRadius(590);
        Light->SetSourceRadius(38);
        Light->RegisterComponent();
        Glow.Add(Light);
    }
    for(int I=0;I<Glow.Num();I++)
    {
        Glow[I]->SetVisibility(I<Count);
        if(I<Count){
            Glow[I]->SetIntensity(2100+1750*Dusk);
            Glow[I]->SetAttenuationRadius(590+105*Dusk);
            Glow[I]->SetVolumetricScatteringIntensity(.38f+.32f*Dusk);
            Glow[I]->SetWorldLocation(Nearby[I]);
        }
    }
}
