/*=============================================================================
	UPak.cpp: Return to Na Pali natives (Unreal Gold).

	PathNodeIterator finds a path of NavigationPoints between two locations
	and lets script walk it. PawnPathNodeIterator only uses the reach specs
	its Pawn fits through.
=============================================================================*/

#include "Engine.h"

#pragma pack (push,4)

class APathNodeIterator : public AActor
{
public:
	class ANavigationPoint* NodePath[64];
	INT NodeCount;
	INT NodeIndex;
	INT NodeCost;
	FVector NodeStart;

	DECLARE_FUNCTION(execBuildPath);
	DECLARE_FUNCTION(execGetFirst);
	DECLARE_FUNCTION(execGetPrevious);
	DECLARE_FUNCTION(execGetCurrent);
	DECLARE_FUNCTION(execGetNext);
	DECLARE_FUNCTION(execGetLast);
	DECLARE_FUNCTION(execGetLastVisible);
	DECLARE_CLASS(APathNodeIterator,AActor,CLASS_Transient)
	NO_DEFAULT_CONSTRUCTOR(APathNodeIterator)

	void BuildPath( FVector Start, FVector End );
	ANavigationPoint* Node( INT i ) { return i>=0 && i<NodeCount ? NodePath[i] : NULL; }
};

class APawnPathNodeIterator : public APathNodeIterator
{
public:
	class APawn* Pawn;

	DECLARE_FUNCTION(execSetPawn);
	DECLARE_CLASS(APawnPathNodeIterator,APathNodeIterator,CLASS_Transient)
	NO_DEFAULT_CONSTRUCTOR(APawnPathNodeIterator)
};

#pragma pack (pop)

IMPLEMENT_PACKAGE(UPak);
IMPLEMENT_CLASS(APathNodeIterator);
IMPLEMENT_CLASS(APawnPathNodeIterator);

/*-----------------------------------------------------------------------------
	Path building.
-----------------------------------------------------------------------------*/

static ANavigationPoint* NearestVisibleNode( ULevel* Level, FVector Location )
{
	ANavigationPoint* Best = NULL;
	FLOAT BestDistSq = 0.f;
	for( ANavigationPoint* Nav=Level->GetLevelInfo()->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
	{
		FLOAT DistSq = (Nav->Location - Location).SizeSquared();
		if( (!Best || DistSq<BestDistSq) && Level->Model->FastLineCheck(Nav->Location,Location) )
		{
			Best = Nav;
			BestDistSq = DistSq;
		}
	}
	return Best;
}

// Dijkstra over the level's reach specs, using the per-node route scratch fields.
void APathNodeIterator::BuildPath( FVector Start, FVector End )
{
	NodeCount = NodeIndex = NodeCost = 0;
	NodeStart = Start;
	ULevel* Level = GetLevel();
	if( !Level || !Level->GetLevelInfo() )
		return;
	ANavigationPoint* From = NearestVisibleNode( Level, Start );
	ANavigationPoint* Goal = NearestVisibleNode( Level, End );
	if( !From || !Goal )
		return;

	APawnPathNodeIterator* PawnIt = Cast<APawnPathNodeIterator>( this );
	APawn* P = PawnIt ? PawnIt->Pawn : NULL;
	INT Radius = P ? appRound(P->CollisionRadius) : 0;
	INT Height = P ? appRound(P->CollisionHeight) : 0;
	INT MoveFlags = P ? P->calcMoveFlags() : 0;

	for( ANavigationPoint* Nav=Level->GetLevelInfo()->NavigationPointList; Nav; Nav=Nav->nextNavigationPoint )
	{
		Nav->visitedWeight = MAXINT;
		Nav->previousPath = NULL;
		Nav->bEndPoint = 0; // Settled.
	}
	TArray<ANavigationPoint*> Open;
	From->visitedWeight = 0;
	Open.AddItem( From );
	while( Open.Num() )
	{
		INT Best = 0;
		for( INT i=1; i<Open.Num(); i++ )
			if( Open(i)->visitedWeight < Open(Best)->visitedWeight )
				Best = i;
		ANavigationPoint* Nav = Open(Best);
		Open.Remove( Best );
		Nav->bEndPoint = 1;
		if( Nav==Goal )
			break;
		for( INT i=0; i<ARRAY_COUNT(Nav->Paths) && Nav->Paths[i]>=0 && Nav->Paths[i]<Level->ReachSpecs.Num(); i++ )
		{
			FReachSpec& Spec = Level->ReachSpecs( Nav->Paths[i] );
			ANavigationPoint* Next = Cast<ANavigationPoint>( Spec.End );
			if( !Next || Next->bEndPoint || Spec.bPruned || (P && !Spec.supports(Radius,Height,MoveFlags)) )
				continue;
			INT Weight = Nav->visitedWeight + Max(1,Spec.distance) + Next->cost;
			if( Weight < Next->visitedWeight )
			{
				if( Next->visitedWeight==MAXINT )
					Open.AddItem( Next );
				Next->visitedWeight = Weight;
				Next->previousPath = Nav;
			}
		}
	}
	if( Goal!=From && !Goal->previousPath )
		return;

	// Count back from the goal, then fill NodePath in walking order; a path
	// longer than NodePath keeps its first nodes.
	INT Length = 1;
	for( ANavigationPoint* Nav=Goal; Nav!=From; Nav=Nav->previousPath )
		Length++;
	ANavigationPoint* Nav = Goal;
	for( INT Skip=Length-ARRAY_COUNT(NodePath); Skip>0; Skip-- )
		Nav = Nav->previousPath;
	NodeCount = Min<INT>( Length, ARRAY_COUNT(NodePath) );
	for( INT i=NodeCount-1; i>=0; i--, Nav=Nav->previousPath )
		NodePath[i] = Nav;
	NodeCost = Goal->visitedWeight;
}

/*-----------------------------------------------------------------------------
	Natives.
-----------------------------------------------------------------------------*/

void APathNodeIterator::execBuildPath( FFrame& Stack, RESULT_DECL )
{
	P_GET_VECTOR(Start);
	P_GET_VECTOR(End);
	P_FINISH;
	BuildPath( Start, End );
}

void APathNodeIterator::execGetFirst( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	NodeIndex = 0;
	*(ANavigationPoint**)Result = Node( NodeIndex );
}

void APathNodeIterator::execGetPrevious( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	if( NodeIndex>=0 )
		NodeIndex--;
	*(ANavigationPoint**)Result = Node( NodeIndex );
}

void APathNodeIterator::execGetCurrent( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	*(ANavigationPoint**)Result = Node( NodeIndex );
}

void APathNodeIterator::execGetNext( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	if( NodeIndex<NodeCount )
		NodeIndex++;
	*(ANavigationPoint**)Result = Node( NodeIndex );
}

void APathNodeIterator::execGetLast( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	NodeIndex = NodeCount-1;
	*(ANavigationPoint**)Result = Node( NodeIndex );
}

// Farthest node along the path still in sight of the start.
void APathNodeIterator::execGetLastVisible( FFrame& Stack, RESULT_DECL )
{
	P_FINISH;
	ULevel* Level = GetLevel();
	INT Last = -1;
	while( Level && Last+1<NodeCount && Level->Model->FastLineCheck(NodePath[Last+1]->Location,NodeStart) )
		Last++;
	if( Last>=0 )
		NodeIndex = Last;
	*(ANavigationPoint**)Result = Node( Last );
}

void APawnPathNodeIterator::execSetPawn( FFrame& Stack, RESULT_DECL )
{
	P_GET_OBJECT(APawn,NewPawn);
	P_FINISH;
	Pawn = NewPawn;
}

IMPLEMENT_FUNCTION(APathNodeIterator,-1,execBuildPath);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetFirst);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetPrevious);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetCurrent);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetNext);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetLast);
IMPLEMENT_FUNCTION(APathNodeIterator,-1,execGetLastVisible);
IMPLEMENT_FUNCTION(APawnPathNodeIterator,-1,execSetPawn);
