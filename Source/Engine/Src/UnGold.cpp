/*=============================================================================
	UnGold.cpp: Unreal Gold 226 support in the UT engine.
=============================================================================*/

#include "EnginePrivate.h"

#if UNREAL_GOLD_226

/*-----------------------------------------------------------------------------
	Native layouts.
-----------------------------------------------------------------------------*/

#include "UnGoldLayouts.inc"

static struct FGoldLayoutRegistrar
{
	FGoldLayoutRegistrar() { appAddNativeLayoutRegistrar( GoldLayouts ); }
} GGoldLayoutRegistrar;

#endif

#if UNREAL_GOLD_226

/*-----------------------------------------------------------------------------
	Engine.TimeDemo (UT moved timedemo into the console).
-----------------------------------------------------------------------------*/

#pragma pack (push,4)
class ENGINE_API ATimeDemo : public AInfo
{
public:
	INT FileAr;			// Slot in GTimeDemoFiles + 1; a script int can't hold a pointer.
	FLOAT TimePassed;
	FLOAT TimeDilation;
	FLOAT StartTime;
	FLOAT LastSecTime;
	FLOAT LastCycleTime;
	FLOAT LastFrameTime;
	FLOAT SquareSum;
	INT FrameNum;
	INT FrameLastSecond;
	INT FrameLastCycle;
	INT CycleCount;
	INT QuitAfterCycles;
	FStringNoInit CycleMessage;
	FStringNoInit CycleResult;
	BITFIELD bSaveToFile:1 GCC_PACK(4);
	BITFIELD bFirstFrame:1;
	FLOAT LastSec GCC_PACK(4);
	FLOAT MinFPS;
	FLOAT MaxFPS;
	class AInterpolationPoint* OldPoint;
	class AActor* NewPoint;
	class UConsole* Console;

	DECLARE_FUNCTION(execOpenFile);
	DECLARE_FUNCTION(execWriteToFile);
	DECLARE_FUNCTION(execCloseFile);
	DECLARE_CLASS(ATimeDemo,AInfo,0)
	NO_DEFAULT_CONSTRUCTOR(ATimeDemo)

	FArchive*& File();
};
#pragma pack (pop)

IMPLEMENT_CLASS(ATimeDemo);

static FArchive* GTimeDemoFiles[4];
static FArchive* GNoTimeDemoFile;

FArchive*& ATimeDemo::File()
{
	if( FileAr>0 && FileAr<=ARRAY_COUNT(GTimeDemoFiles) )
		return GTimeDemoFiles[FileAr-1];
	GNoTimeDemoFile = NULL;
	return GNoTimeDemoFile;
}

void ATimeDemo::execOpenFile( FFrame& Stack, RESULT_DECL )
{
	guard(ATimeDemo::execOpenFile);
	P_FINISH;
	if( File() )
		return;
	for( INT i=0; i<ARRAY_COUNT(GTimeDemoFiles); i++ )
		if( !GTimeDemoFiles[i] )
		{
			// Next to the saves, the one folder known to be writable.
			GTimeDemoFiles[i] = GFileManager->CreateFileWriter( *(GSys->SavePath + PATH_SEPARATOR TEXT("TimeDemo.txt")), FILEWRITE_EvenIfReadOnly );
			FileAr = GTimeDemoFiles[i] ? i+1 : 0;
			break;
		}
	unguardexec;
}

void ATimeDemo::execWriteToFile( FFrame& Stack, RESULT_DECL )
{
	guard(ATimeDemo::execWriteToFile);
	P_GET_STR(Text);
	P_FINISH;
	if( File() )
	{
		Text += TEXT("\r\n");
		File()->Serialize( const_cast<TCHAR*>(*Text), Text.Len()*sizeof(TCHAR) );
	}
	unguardexec;
}

void ATimeDemo::execCloseFile( FFrame& Stack, RESULT_DECL )
{
	guard(ATimeDemo::execCloseFile);
	P_FINISH;
	if( File() )
	{
		delete File();
		File() = NULL;
	}
	FileAr = 0;
	unguardexec;
}

IMPLEMENT_FUNCTION(ATimeDemo,-1,execOpenFile);
IMPLEMENT_FUNCTION(ATimeDemo,-1,execWriteToFile);
IMPLEMENT_FUNCTION(ATimeDemo,-1,execCloseFile);

/*-----------------------------------------------------------------------------
	StatLogFile.GetPlayerChecksum( PlayerName, Secret ).
-----------------------------------------------------------------------------*/

void AStatLogFile::execGetPlayerChecksum( FFrame& Stack, RESULT_DECL )
{
	guard(AStatLogFile::execGetPlayerChecksum);
	P_GET_STR(PlayerName);
	P_GET_STR(Secret);
	P_FINISH;
	FMD5Context Context;
	appMD5Init( &Context );
	appMD5Update( &Context, (BYTE*)*PlayerName, PlayerName.Len()*sizeof(TCHAR) );
	appMD5Update( &Context, (BYTE*)*Secret, Secret.Len()*sizeof(TCHAR) );
	BYTE Digest[16];
	appMD5Final( Digest, &Context );
	FString Checksum;
	for( INT i=0; i<16; i++ )
		Checksum += FString::Printf( TEXT("%02x"), Digest[i] );
	*(FString*)Result = Checksum;
	unguardexec;
}

IMPLEMENT_FUNCTION(AStatLogFile,-1,execGetPlayerChecksum);

#endif
