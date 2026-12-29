#pragma once
#include "Vale.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace Vale {
// Older saves record the original module in a serialized FString at the end
// of the Unreal save header. Only translate that field, never the payload.
inline UValeSave* ReadWorld(const FString& Slot)
{
    TArray<uint8> Bytes;
    if(!UGameplayStatics::LoadDataFromSlot(Bytes,Slot,0) || Bytes.Num()<32 ||
        FMemory::Memcmp(Bytes.GetData(),"GVAS",4)!=0)return nullptr;
    auto Header=UGameplayStatics::StripSaveGameHeader(Bytes);
    int64 End=Header.Tell();
    if(Header.IsError() || End<8 || End>=Bytes.Num())return nullptr;
    FString Expected=UValeSave::StaticClass()->GetPathName();
    TArray<uint8> ClassField;
    FMemoryWriter Writer(ClassField,true);Writer<<Expected;
    auto Matches=[&](const TArray<uint8>& Field){
        return End>=Field.Num() && FMemory::Memcmp(Bytes.GetData()+End-Field.Num(),Field.GetData(),Field.Num())==0;
    };
    if(!Matches(ClassField)){
#if MILES_SOURCE_EDITION
        return nullptr;
#else
        FString Legacy;
        if(!GConfig->GetString(TEXT("LegacyWorld"),TEXT("LegacyClass"),Legacy,GEngineIni) || Legacy.IsEmpty())return nullptr;
        TArray<uint8> OldField;
        FMemoryWriter Prior(OldField,true);Prior<<Legacy;
        if(!Matches(OldField))return nullptr;
        TArray<uint8> Converted;
        Converted.Append(Bytes.GetData(),int32(End)-OldField.Num());
        Converted.Append(ClassField);
        Converted.Append(Bytes.GetData()+End,Bytes.Num()-int32(End));
        auto* Imported=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Converted));
        UE_LOG(LogTemp,Display,TEXT("Legacy world import succeeded=%d"),int(Imported!=nullptr));
        return Imported;
#endif
    }
    return Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
}
}
