#include "Life/NefesMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

UStaticMesh* NefesMesh::Find(const FString& Name) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Mesh/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet); }
FLinearColor NefesMesh::Color(nefes::Folk Folk)
{
	static const FLinearColor All[] = { FColor(0xB8, 0x32, 0x2A), FColor(0x2F, 0x4A, 0x8C), FColor(0xC9, 0x8B, 0x45), FColor(0xE9, 0xA2, 0x3B), FColor(0xA8, 0x9A, 0x86) };
	return All[int32(Folk)];
}
bool NefesMesh::Calls(nefes::Folk Folk, int32 Look)
{
	switch (Folk)
	{
	case nefes::Folk::Kor: return Look == 1 || Look == 3 || Look == 4;      // smith, night watch, glassblower
	case nefes::Folk::Kaya: return Look == 0;                               // the man with the mustache
	case nefes::Folk::Esin: return Look == 1;                               // the woman with the disc on her back
	default: return Look == 1 || Look == 5;
	}
}
int32 NefesMesh::LookOf(const nefes::Person& P)
{
	static const int32 Alike[4][4] = { { 0, 5, 6, 8 }, { 1, 7, 1, 7 }, { 2, 2, 2, 2 }, { 3, 4, 3, 4 } };
	static TMap<int32, bool> Is; const int32 Folk = FMath::Min(int32(P.folk), 3), Look = Alike[P.look & 3][uint32(P.id) * 2654435769u >> 30];
	if (!P.elder.empty() || P.look > 3) return P.look;
	if (P.caller && P.look != 2) return Calls(P.folk, P.look) ? P.look : P.folk == nefes::Folk::Kaya ? 0 : 1;      // who calls looks like somebody who may
	if (Look == P.look) return P.look;
	const int32 Key = Folk * 16 + Look; if (!Is.Contains(Key)) Is.Add(Key, Find(FString::Printf(TEXT("insan_%s_%d"), UTF8_TO_TCHAR(nefes::FolkIds[Folk]), Look)) != nullptr);
	return Is[Key] ? Look : P.look;
}
float NefesMesh::High(const nefes::BuildingDef& Def)
{
	static TMap<FString, float> Known;
	const FString Name = UNefesTown::Say(Def.mesh);
	if (const float* H = Known.Find(Name)) return *H;
	const UStaticMesh* M = Find(Name);
	return Known.Add(Name, M ? M->GetBoundingBox().Max.Z / 100 : Def.kind == "sus" ? 1.5f : 4.f);
}
static UInstancedStaticMeshComponent* Empty(AActor* Owner, int32 Numbers)
{
	UInstancedStaticMeshComponent* M = NewObject<UInstancedStaticMeshComponent>(Owner);
	M->SetupAttachment(Owner->GetRootComponent());
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCanEverAffectNavigation(false);
	M->SetGenerateOverlapEvents(false);
	M->NumCustomDataFloats = Numbers;
	Owner->AddInstanceComponent(M);
	return M;
}
UInstancedStaticMeshComponent* NefesMesh::Many(AActor* Owner, UStaticMesh* Mesh, int32 Numbers)
{
	UInstancedStaticMeshComponent* M = Empty(Owner, Numbers);
	M->SetStaticMesh(Mesh);
	M->RegisterComponent();
	return M;
}
UInstancedStaticMeshComponent* NefesMesh::Many(AActor* Owner, const FString& Name, nefes::Folk Folk, FVector Metres)
{
	UInstancedStaticMeshComponent* M = Empty(Owner, 5);
	UStaticMesh* Mesh = Find(Name);
	if (!Mesh)
	{
		// One block for each size is enough: they are only stand-ins.
		static TMap<FIntVector, UStaticMesh*> Blocks;
		UStaticMesh*& B = Blocks.FindOrAdd(FIntVector(Metres * 100));
		if (!B) { FNefesShape S; S.Box(FVector3f(0, 0, Metres.Z * 50), FVector3f(Metres) * 100, FColor::White); B = S.Done(TEXT("Block")); }
		Mesh = B;
		if (UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Block"))) { UMaterialInstanceDynamic* Dye = UMaterialInstanceDynamic::Create(Paint, M); Dye->SetVectorParameterValue("Color", Color(Folk)); M->SetMaterial(0, Dye); }
	}
	else if (Name.StartsWith(TEXT("insan_")) == false) for (int32 K = 0; K < Mesh->GetStaticMaterials().Num(); ++K)
	{	// how the painting of its people leans (NefesFolk in NefesLife.ush)
		UMaterialInstanceDynamic* Dye = UMaterialInstanceDynamic::Create(Mesh->GetMaterial(K), M); Dye->SetScalarParameterValue("Folk", int32(Folk)); M->SetMaterial(K, Dye);
	}
	M->SetStaticMesh(Mesh);
	M->RegisterComponent();
	return M;
}
void NefesMesh::Set(UInstancedStaticMeshComponent* M, const TArray<FTransform>& At, const TArray<float>& Numbers)
{
	if (M->GetInstanceCount() != At.Num())
	{
		M->ClearInstances();
		if (At.IsEmpty()) return;
		M->AddInstances(At, false, true, false);
	}
	else if (At.IsEmpty()) return;
	else M->BatchUpdateInstancesTransforms(0, At, true, false, true);
	M->SetCustomData(0, At.Num() - 1, Numbers);
}

static const FName Slot("Paint");      // by this name a finished game finds the paint of a mesh
FNefesShape::FNefesShape() : A(D) { A.Register(); G = D.CreatePolygonGroup(); A.GetPolygonGroupMaterialSlotNames()[G] = Slot; }
void FNefesShape::Face(TConstArrayView<FVector3f> P, FColor Dye)
{
	static const FVector2f Corner[] = { FVector2f(0, 1), FVector2f(1, 1), FVector2f(1, 0), FVector2f(0, 0) };
	const FVector3f N = (FVector3f::CrossProduct(P[1] - P[0], P[2] - P[0]) + FVector3f::CrossProduct(P[2] - P[0], P.Last() - P[0])).GetSafeNormal();
	TArray<FVertexInstanceID> C;
	for (int32 I = 0; I < P.Num(); ++I)
	{
		const FVertexID V = D.CreateVertex();
		A.GetVertexPositions()[V] = P[I];
		C.Add(D.CreateVertexInstance(V));
		A.GetVertexInstanceNormals()[C.Last()] = N;
		A.GetVertexInstanceColors()[C.Last()] = FVector4f(FLinearColor(Dye));
		A.GetVertexInstanceUVs().Set(C.Last(), 0, Corner[I & 3]);
	}
	Algo::Reverse(C);
	D.CreatePolygon(G, C);
}
void FNefesShape::Box(FVector3f Middle, FVector3f Size, FColor Dye)
{
	for (int32 K = 0; K < 6; ++K)
	{
		const int32 X = K % 3, Y = (X + 1) % 3, Z = (X + 2) % 3;
		const float S = K < 3 ? 1 : -1;
		FVector3f P[4];
		for (int32 I = 0; I < 4; ++I) { P[I][X] = S; P[I][Y] = (I == 1 || I == 2 ? 1 : -1) * S; P[I][Z] = I >= 2 ? 1 : -1; P[I] = P[I] * Size / 2 + Middle; }
		Face(P, Dye);
	}
}
void FNefesShape::Wheel(TConstArrayView<FVector2f> Line, int32 Sides, FColor Dye, FVector3f At)
{
	for (int32 I = 0; I + 1 < Line.Num(); ++I)
		for (int32 K = 0; K < Sides; ++K)
		{
			const float U = 2 * UE_PI * K / Sides, V = 2 * UE_PI * (K + 1) / Sides;
			auto On = [&](const FVector2f& L, float W) { return At + FVector3f(FMath::Cos(W) * L.X, FMath::Sin(W) * L.X, L.Y); };
			Face({ On(Line[I], U), On(Line[I], V), On(Line[I + 1], V), On(Line[I + 1], U) }, Dye);
		}
}
UStaticMesh* FNefesShape::Done(const TCHAR* Paint, float Around)
{
	UStaticMesh* New = NewObject<UStaticMesh>();
	New->AddToRoot();                              // made once, kept as long as the game runs
	New->GetStaticMaterials().Add(FStaticMaterial(LoadObject<UMaterialInterface>(nullptr, *(FString(TEXT("/Game/Paint/")) + Paint)), Slot));
	New->SetPositiveBoundsExtension(FVector(Around)); New->SetNegativeBoundsExtension(FVector(Around));
	UStaticMesh::FBuildMeshDescriptionsParams P;
	P.bFastBuild = true; P.bBuildSimpleCollision = false;
	New->BuildFromMeshDescriptions({ &D }, P);
	return New;
}
