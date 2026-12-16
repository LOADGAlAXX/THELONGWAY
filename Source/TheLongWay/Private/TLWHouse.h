#pragma once

class AActor;
class UWorld;

namespace TLWHouse
{
    AActor* FindStarter(UWorld& World);
    void Prepare(AActor& House);
    void Release(AActor& House);
}
