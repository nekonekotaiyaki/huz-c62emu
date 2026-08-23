//--------------------------------------------------------------------------------------------------
// File		: rootsignature.cpp
// Desc		: ルートシグネーチャー 
//--------------------------------------------------------------------------------------------------
#include "rootsignature.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// RootSignature
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RootSignature::RootSignature()
{
	mSig = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~RootSignature
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
RootSignature::~RootSignature()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// clear
// Desc		: コンテナをクリア 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::clear()
{
	mRanges.clear();
	mParams.clear();
	shutdown();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addCBV
// Desc		: CBVパラメータを追加 
// Param	: レジスタ番号  
//			: スペース番号 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::addCBV(u32 reg, u32 space)
{
	D3D12_ROOT_PARAMETER1 param = {};
	param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
	param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	param.Descriptor.ShaderRegister = reg;
	param.Descriptor.RegisterSpace = space;
	mParams.push_back(param);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addSRV
// Desc		: SRVパラメータを追加 
// Param	: レジスタ番号  
//			: スペース番号 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::addSRV(u32 reg, u32 space)
{
	D3D12_ROOT_PARAMETER1 param = {};
	param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
	param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	param.Descriptor.ShaderRegister = reg;
	param.Descriptor.RegisterSpace = space;
	mParams.push_back(param);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addUAV
// Desc		: UAVパラメータを追加 
// Param	: レジスタ番号  
//			: スペース番号 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::addUAV(u32 reg, u32 space)
{
	D3D12_ROOT_PARAMETER1 param = {};
	param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
	param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	param.Descriptor.ShaderRegister = reg;
	param.Descriptor.RegisterSpace = space;
	mParams.push_back(param);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addTable
// Desc		: ディスクリプターテーブルパラメータを追加 
// Param	: レンジタイプ 
//			: レジスタ番号  
//			: ディスクリプタの数 
//			: スペース番号 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::addTable(D3D12_DESCRIPTOR_RANGE_TYPE type, u32 reg, u32 num, u32 space)
{
	// テーブルのデータ領域を確保 
	mRanges.emplace_back();

	// 設定 
	std::vector<D3D12_DESCRIPTOR_RANGE1> &table = mRanges.back();
	D3D12_DESCRIPTOR_RANGE1 range = {};
	range.RangeType = type;
	range.BaseShaderRegister = reg;
	range.NumDescriptors = num;
	range.RegisterSpace = space;
	range.Flags = D3D12_DESCRIPTOR_RANGE_FLAG_NONE;
	range.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
	table.push_back(range);

	// パラメータに追加 
	D3D12_ROOT_PARAMETER1 param = {};
	param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	param.DescriptorTable.NumDescriptorRanges = (u32)table.size();
	param.DescriptorTable.pDescriptorRanges = table.data();
	mParams.push_back(param);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// build
// Desc		: ID3D12RootSignatureを生成する 
// Param	: ID3D12Device*
//			: フラグ 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::build(ID3D12Device *dev, D3D12_ROOT_SIGNATURE_FLAGS flags)
{
	// オブジェクトが生きているなら削除しておく 
	shutdown();

	// 作成情報を設定 
	D3D12_VERSIONED_ROOT_SIGNATURE_DESC desc = {};
	desc.Version = D3D_ROOT_SIGNATURE_VERSION_1_1;
	desc.Desc_1_1.NumParameters = (u32)mParams.size();
	desc.Desc_1_1.pParameters = mParams.data();
	desc.Desc_1_1.NumStaticSamplers = 0;
	desc.Desc_1_1.pStaticSamplers = nullptr;
	desc.Desc_1_1.Flags = flags;

	// シリアライズ 
	ID3DBlob *sigBlob = nullptr;
	ID3DBlob *errBlob = nullptr;
	HRESULT hr = D3D12SerializeVersionedRootSignature(&desc, &sigBlob, &errBlob);
	if (FAILED(hr)) {
		if (errBlob) {
			C62EMU_LOG_ERROR("d3d12", (char*)errBlob->GetBufferPointer());
			errBlob->Release();
		}
		if (sigBlob) {
			sigBlob->Release();
		}
		return (-1);
	}

	// 作成 
	hr = dev->CreateRootSignature(
		0,
		sigBlob->GetBufferPointer(),
		sigBlob->GetBufferSize(),
		IID_PPV_ARGS(&mSig));

	// 破棄 
	sigBlob->Release();

	// 失敗かどうか 
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to craete root signature.: 0x%x", hr);
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄する 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 RootSignature::shutdown()
{
	if (mSig) {
		mSig->Release();
		mSig = nullptr;
	}
	return (0);
}

}	// c62emu

