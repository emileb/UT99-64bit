// Auto aim engine option (-AutoAim=true).
//
// Every weapon gets its shot direction from the script function
// PlayerPawn.AdjustAim(). With the option on, calls to it land in execAutoAim()
// below, which runs the original and then helps if it left the aim unchanged.
// Thrown weapons use AdjustToss() and are not affected.
// The same file is used by UE1 and UT99 (RESULT_DECL only exists in the latter).

#include <math.h>
#include <string.h>
#include "Engine.h"
#include "UnNet.h"

#ifdef RESULT_DECL
#define AIM_RESULT RESULT_DECL
#define AIM_NATIVE iNative
#define AIM_TEXT(s) TEXT(s)
#define AIM_CONNECTIONS ClientConnections
#else
#define AIM_RESULT BYTE*& Result
#define AIM_NATIVE iIntrinsic
#define AIM_TEXT(s) s
#define AIM_CONNECTIONS Connections
#endif

static const FLOAT AIM_RANGE = 4000.f;
static const FLOAT AIM_YAW   = 4.f * 65536.f / 360.f;  // past the target's edge
static const FLOAT AIM_PITCH = 16.f * 65536.f / 360.f;
static const FLOAT AIM_MIN_FOV = 80.f;                 // zoomed in below this, no help

typedef void (UObject::*ScriptFunc)(FFrame&, AIM_RESULT);
static UFunction *s_adjustAim = NULL;
static ScriptFunc s_originalFunc = NULL;

class AAutoAimPawn : public APlayerPawn
{
public:
    void execAutoAim(FFrame& Stack, AIM_RESULT);
    UBOOL allowed();
    UBOOL isEnemy(APawn *other);
    void assist(FVector start, FRotator &aim);
};

// Never in a game with other people.
UBOOL AAutoAimPawn::allowed()
{
    ALevelInfo *info = GetLevel()->GetLevelInfo();
    UNetDriver *net = GetLevel()->NetDriver;
    return Player && FovAngle >= AIM_MIN_FOV
        && (info->NetMode == NM_Standalone
            || (info->NetMode == NM_ListenServer && (!net || net->AIM_CONNECTIONS.Num() == 0)));
}

UBOOL AAutoAimPawn::isEnemy(APawn *other)
{
    if (other == this || other->Health <= 0 || other->bHidden || !other->bProjTarget)
        return 0;
    // Nali, cows and other harmless creatures.
    if (!other->bIsPlayer && (other->AttitudeToPlayer < ATTITUDE_Hate || other->AttitudeToPlayer > ATTITUDE_Threaten))
        return 0;
#ifdef RESULT_DECL
    AGameInfo *game = GetLevel()->GetLevelInfo()->Game;
    if (game && game->bTeamGame && PlayerReplicationInfo && other->PlayerReplicationInfo
        && PlayerReplicationInfo->Team == other->PlayerReplicationInfo->Team)
        return 0;
#endif
    return 1;
}

void AAutoAimPawn::assist(FVector start, FRotator &aim)
{
    FVector dir = aim.Vector();

    // Already on something that can be shot.
    FCheckResult hit;
    if (!GetLevel()->SingleLineCheck(hit, this, start + dir * AIM_RANGE, start, TRACE_ProjTargets)
        && hit.Actor && hit.Actor->bProjTarget)
        return;

    // Yaw error means less the further up or down the player looks.
    const FLOAT yawScale = sqrtf(dir.X * dir.X + dir.Y * dir.Y);
    const FRotator view = aim;
    // The crosshair is seen from the eye, start is the weapon's muzzle.
    FVector eye = Location;
    eye.Z += EyeHeight;
    FLOAT best = 0.f;
    UBOOL found = 0;

    for (APawn *p = GetLevel()->GetLevelInfo()->PawnList; p; p = p->nextPawn)
    {
        if (!isEnemy(p))
            continue;

        // Upper body, middle, head: the first one that isn't behind a wall.
        static const FLOAT heights[] = { 0.3f, 0.f, 0.8f };
        for (INT i = 0; i < 3; i++)
        {
            FVector spot = p->Location;
            spot.Z += heights[i] * p->CollisionHeight;
            FVector delta = spot - eye;
            FLOAT dist = delta.Size();
            if (dist < 1.f || dist > AIM_RANGE || (delta | dir) <= 0.f)
                continue;

            FRotator to = delta.Rotation();
            const FLOAT toUnits = 65536.f / (2.f * 3.14159265f);
            FLOAT yaw = fabsf((FLOAT)(SWORD)(to.Yaw - view.Yaw)) * yawScale - atanf(p->CollisionRadius / dist) * toUnits;
            FLOAT pitch = fabsf((FLOAT)(SWORD)(to.Pitch - view.Pitch)) - atanf(p->CollisionHeight / dist) * toUnits;
            yaw = yaw > 0.f ? yaw : 0.f;
            pitch = pitch > 0.f ? pitch : 0.f;
            if (yaw > AIM_YAW || pitch > AIM_PITCH)
                continue;

            // Closest to the crosshair wins (sideways counts more), then the nearest.
            FLOAT score = yaw * 3.f + pitch + dist * 0.1f;
            if (found && score >= best)
                break;
            if (!GetLevel()->SingleLineCheck(hit, this, spot, start, TRACE_VisBlocking))
                continue;

            found = 1;
            best = score;
            aim = (spot - start).Rotation();
            break;
        }
    }
}

void AAutoAimPawn::execAutoAim(FFrame& Stack, AIM_RESULT)
{
    UFunction *func = s_adjustAim;
    alignas(16) BYTE parms[256];
    memset(parms, 0, sizeof(parms));

    // Read the caller's parameters, projStart is the second.
    FVector start(0, 0, 0);
    INT index = 0;
    for (UProperty *prop = (UProperty*)func->Children; *Stack.Code != EX_EndFunctionParms; prop = (UProperty*)prop->Next, index++)
    {
        BYTE *dest = parms + prop->Offset;
#ifdef RESULT_DECL
        Stack.Step(Stack.Object, dest);
#else
        BYTE *value = dest;
        Stack.Step(Stack.Object, value);
        if (value != dest)
            appMemcpy(dest, value, prop->GetSize());
#endif
        if (index == 1)
            start = *(FVector*)dest;
    }
    Stack.Code++;

    // The original script: also warns the target, so monsters still dodge.
    const ScriptFunc hook = func->Func;
    func->Func = s_originalFunc;
    func->AIM_NATIVE = 0;
    ProcessEvent(func, parms);
    func->Func = hook;
    func->AIM_NATIVE = 1;

    FRotator aim = *(FRotator*)(parms + func->ReturnValueOffset);
    if (aim.Pitch == ViewRotation.Pitch && aim.Yaw == ViewRotation.Yaw && allowed())
        assist(start, aim);
    *(FRotator*)Result = aim;
}

// Called every tick on the engine thread, only does something once.
void InstallAutoAim(APlayerPawn *pawn)
{
    static UBOOL parsed = 0, enabled = 0;
    if (!parsed)
    {
        parsed = 1;
        ParseUBOOL(appCmdLine(), AIM_TEXT("AutoAim="), enabled);
    }
    if (!enabled || s_adjustAim || !pawn)
        return;

    UFunction *func = pawn->FindFunction(FName(AIM_TEXT("AdjustAim")));
    if (!func || func->ParmsSize > 256 || func->AIM_NATIVE)
        return;
    s_adjustAim = func;
    s_originalFunc = func->Func;
    func->Func = static_cast<ScriptFunc>(&AAutoAimPawn::execAutoAim);
    func->AIM_NATIVE = 1;
    debugf(AIM_TEXT("Auto aim on"));
}
