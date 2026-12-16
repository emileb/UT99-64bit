/*=============================================================================
	UnNativeLayout.h: name-based native class layouts.

	Unreal Gold 226 scripts declare some native classes with members in a
	different order than the UT C++ classes. A registered class takes, for
	each script property, the offset of the C++ member with the same name.
=============================================================================*/

#if UNREAL_GOLD_226

struct FNativeLayoutField
{
	UClass*			Owner;
	const TCHAR*	Name;		// Script property name.
	const TCHAR*	Type;		// Property class, e.g. "IntProperty".
	INT				Offset;
	INT				Size;		// Whole member, all elements.
	INT				Dim;		// C++ element count.
	DWORD			BoolMask;
};

typedef void (*FNativeLayoutRegistrar)();

// Safe from static constructors; registrars run on the first Link.
CORE_API void appAddNativeLayoutRegistrar( FNativeLayoutRegistrar Registrar );
CORE_API void appRegisterNativeLayout( UClass* Owner, const TCHAR* Name, const TCHAR* Type, INT Offset, INT Size, INT Dim, DWORD BoolMask );

template<class T> struct TNativeDim { enum { N=1 }; };
template<class T,size_t K> struct TNativeDim<T[K]> { enum { N=(INT)K }; };

// Bitfields have no offset: set one in a zeroed buffer and find its bit.
template<class T> void appRegisterNativeBool( UClass* Owner, const TCHAR* Name, void (*Set)(T*) )
{
	BYTE* Buffer = (BYTE*)appMalloc( sizeof(T), TEXT("NativeLayout") );
	appMemzero( Buffer, sizeof(T) );
	Set( (T*)Buffer );
	INT Word = -1;
	for( INT i=0; i<(INT)sizeof(T) && Word<0; i++ )
		if( Buffer[i] )
			Word = i & ~3;
	check(Word>=0);
	DWORD Mask;
	appMemcpy( &Mask, Buffer+Word, sizeof(DWORD) );
	appFree( Buffer );
	appRegisterNativeLayout( Owner, Name, TEXT("BoolProperty"), Word, sizeof(DWORD), 1, Mask );
}

#define NATIVE_LAYOUT_ALIAS(Class,Member,Name,Type) \
	appRegisterNativeLayout( Class::StaticClass(), TEXT(#Name), TEXT(#Type), (INT)STRUCT_OFFSET(Class,Member), \
		(INT)sizeof(((Class*)0)->Member), TNativeDim<decltype(((Class*)0)->Member)>::N, 0 );
#define NATIVE_LAYOUT_FIELD(Class,Member,Type) NATIVE_LAYOUT_ALIAS(Class,Member,Member,Type)
#define NATIVE_LAYOUT_BOOL(Class,Member) \
	appRegisterNativeBool<Class>( Class::StaticClass(), TEXT(#Member), [](Class* P){ P->Member=1; } );

#endif
