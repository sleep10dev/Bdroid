/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * \file
 * Stubs de link **exclusivos do executável de teste no host Windows (MinGW)**.
 *
 * O alvo real do Bdroid é o Android: lá o clang/lld compila cada função em
 * sua própria seção e o `--gc-sections` do link remove todo o código de
 * leitura/escrita de `.blend` e de DNA que o app não usa. No link PE do
 * MinGW isso não acontece: as instanciações COMDAT (`FunctionRef::callback_fn`,
 * `dna::sdna_struct_id_get<T>`, ...) são mantidas inteiras, arrastando
 * `BlendWriter`, `blo_read_*` e o registro de IDProperty — camadas que o
 * Bdroid propositalmente não porta.
 *
 * Este arquivo existe só para o smoke test rodar no PC sem aparelho. Cada
 * símbolo abaixo **aborta** com mensagem clara se algum dia for chamado: nada
 * aqui implementa comportamento. No Android este arquivo não é compilado.
 *
 * Os nomes são os símbolos já demanglados pelo GCC (Itanium ABI). Se a árvore
 * do Blender mudar e o link reclamar de um símbolo novo, basta acrescentá-lo
 * aqui no mesmo formato.
 */

#include <stdio.h>
#include <stdlib.h>

static void bdroid_stub_abort(const char *symbol)
{
  fprintf(stderr,
          "Bdroid: simbolo de .blend/DNA chamado no host (%s).\n"
          "Esse caminho nao faz parte do Bdroid; o smoke test nao deveria "
          "chegar aqui.\n",
          symbol);
  abort();
}

#define BDROID_STUB(symbol) \
  void bdroid_stub_##__LINE__(void) __asm__(symbol); \
  void bdroid_stub_##__LINE__(void) { bdroid_stub_abort(symbol); }

/* --- blenlib: acesso a arquivos (fileops_c.cc fica fora do build) --- */
void bdroid_stub_fileops_1(void) __asm__("_ZN7blender10BLI_accessEPKci");
void bdroid_stub_fileops_1(void) { bdroid_stub_abort("BLI_access"); }
void bdroid_stub_fileops_2(void) __asm__("_ZN7blender10BLI_deleteEPKcbb");
void bdroid_stub_fileops_2(void) { bdroid_stub_abort("BLI_delete"); }
void bdroid_stub_fileops_3(void) __asm__("_ZN7blender9BLI_fopenEPKcS1_");
void bdroid_stub_fileops_3(void) { bdroid_stub_abort("BLI_fopen"); }
void bdroid_stub_fileops_4(void) __asm__("_ZN7blender32BLI_windows_get_default_root_dirEPc");
void bdroid_stub_fileops_4(void) { bdroid_stub_abort("BLI_windows_get_default_root_dir"); }

/* --- blenloader: escrita de .blend --- */
void bdroid_stub_blend_01(void) __asm__(
    "_ZN7blender11BlendWriter12write_sharedEPKvyPKNS_19ImplicitSharingInfoENS_11FunctionRefIFvvEEE");
void bdroid_stub_blend_01(void) { bdroid_stub_abort("BlendWriter::write_shared"); }
void bdroid_stub_blend_02(void) __asm__("_ZN7blender11BlendWriter16write_int8_arrayExPKa");
void bdroid_stub_blend_02(void) { bdroid_stub_abort("BlendWriter::write_int8_array"); }
void bdroid_stub_blend_03(void) __asm__("_ZN7blender11BlendWriter17write_float_arrayExPKf");
void bdroid_stub_blend_03(void) { bdroid_stub_abort("BlendWriter::write_float_array"); }
void bdroid_stub_blend_04(void) __asm__("_ZN7blender11BlendWriter17write_uint8_arrayExPKh");
void bdroid_stub_blend_04(void) { bdroid_stub_abort("BlendWriter::write_uint8_array"); }
void bdroid_stub_blend_05(void) __asm__("_ZN7blender11BlendWriter18write_float3_arrayExPKf");
void bdroid_stub_blend_05(void) { bdroid_stub_abort("BlendWriter::write_float3_array"); }
void bdroid_stub_blend_06(void) __asm__(
    "_ZN7blender11BlendWriter18write_struct_by_idEiPKvNS_11FunctionRefIFvRNS_21BlendStructWriterVoidEEEE");
void bdroid_stub_blend_06(void) { bdroid_stub_abort("BlendWriter::write_struct_by_id"); }
void bdroid_stub_blend_07(void) __asm__(
    "_ZN7blender11BlendWriter24write_struct_array_by_idEixPKvNS_11FunctionRefIFvRNS_21BlendStructWriterVoidEEEE");
void bdroid_stub_blend_07(void) { bdroid_stub_abort("BlendWriter::write_struct_array_by_id"); }
void bdroid_stub_blend_08(void) __asm__(
    "_ZN7blender11BlendWriter26write_struct_array_by_nameEPKcxPKvNS_11FunctionRefIFvRNS_21BlendStructWriterVoidEEEE");
void bdroid_stub_blend_08(void) { bdroid_stub_abort("BlendWriter::write_struct_array_by_name"); }
void bdroid_stub_blend_09(void) __asm__(
    "_ZN7blender11BlendWriter35write_struct_array_at_address_by_idEixPKvS2_NS_11FunctionRefIFvRNS_21BlendStructWriterVoidEEEE");
void bdroid_stub_blend_09(void) { bdroid_stub_abort("BlendWriter::write_struct_array_at_address_by_id"); }
void bdroid_stub_blend_10(void) __asm__("_ZNK7blender11BlendWriter7is_undoEv");
void bdroid_stub_blend_10(void) { bdroid_stub_abort("BlendWriter::is_undo"); }
void bdroid_stub_blend_11(void) __asm__("_ZNK7blender11BlendWriter8filepathEv");
void bdroid_stub_blend_11(void) { bdroid_stub_abort("BlendWriter::filepath"); }

/* --- blenloader: leitura de .blend --- */
void bdroid_stub_read_01(void) __asm__("_ZN7blender19blo_read_array_implEPNS_15BlendDataReaderExiyPPv");
void bdroid_stub_read_01(void) { bdroid_stub_abort("blo_read_array_impl"); }
void bdroid_stub_read_02(void) __asm__(
    "_ZN7blender20blo_read_shared_implEPNS_15BlendDataReaderEPPKvNS_11FunctionRefIFPKNS_19ImplicitSharingInfoEvEEE");
void bdroid_stub_read_02(void) { bdroid_stub_abort("blo_read_shared_impl"); }
void bdroid_stub_read_03(void) __asm__("_ZN7blender20blo_read_struct_implEPNS_15BlendDataReaderEPKvy");
void bdroid_stub_read_03(void) { bdroid_stub_abort("blo_read_struct_impl"); }
void bdroid_stub_read_04(void) __asm__(
    "_ZN7blender29BLO_read_struct_by_name_arrayEPNS_15BlendDataReaderENS_9StringRefExPKv");
void bdroid_stub_read_04(void) { bdroid_stub_abort("BLO_read_struct_by_name_array"); }
void bdroid_stub_read_05(void) __asm__("_ZN7blender24IDP_struct_type_registerERKNS_24IDPropertyStructTypeInfoE");
void bdroid_stub_read_05(void) { bdroid_stub_abort("IDP_struct_type_register"); }

/* --- DNA (sdna): ids de struct só existem no makesdna, que não portamos --- */
void bdroid_stub_dna_01(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_12CurveProfileEEEiv");
void bdroid_stub_dna_01(void) { bdroid_stub_abort("sdna_struct_id_get<CurveProfile>"); }
void bdroid_stub_dna_02(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_13GridPaintMaskEEEiv");
void bdroid_stub_dna_02(void) { bdroid_stub_abort("sdna_struct_id_get<GridPaintMask>"); }
void bdroid_stub_dna_03(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_15CustomDataLayerEEEiv");
void bdroid_stub_dna_03(void) { bdroid_stub_abort("sdna_struct_id_get<CustomDataLayer>"); }
void bdroid_stub_dna_04(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_17CurveProfilePointEEEiv");
void bdroid_stub_dna_04(void) { bdroid_stub_abort("sdna_struct_id_get<CurveProfilePoint>"); }
void bdroid_stub_dna_05(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_18CustomDataExternalEEEiv");
void bdroid_stub_dna_05(void) { bdroid_stub_abort("sdna_struct_id_get<CustomDataExternal>"); }
void bdroid_stub_dna_06(void) __asm__("_ZN7blender3dna18sdna_struct_id_getINS_6MDispsEEEiv");
void bdroid_stub_dna_06(void) { bdroid_stub_abort("sdna_struct_id_get<MDisps>"); }

/* --- blenkernel/atributos: dependem de Mesh/DNA, fora do núcleo do Bdroid --- */
void bdroid_stub_attr_01(void) __asm__("_ZN7blender23BKE_uv_map_pin_name_getENS_9StringRefEPc");
void bdroid_stub_attr_01(void) { bdroid_stub_abort("BKE_uv_map_pin_name_get"); }
void bdroid_stub_attr_02(void) __asm__("_ZN7blender35BKE_main_blendfile_path_from_globalEv");
void bdroid_stub_attr_02(void) { bdroid_stub_abort("BKE_main_blendfile_path_from_global"); }
void bdroid_stub_attr_03(void) __asm__("_ZN7blender36BKE_main_blendfile_path_from_libraryERKNS_7LibraryE");
void bdroid_stub_attr_03(void) { bdroid_stub_abort("BKE_main_blendfile_path_from_library"); }
void bdroid_stub_attr_04(void) __asm__("_ZN7blender36BM_attribute_stored_in_bmesh_builtinENS_9StringRefE");
void bdroid_stub_attr_04(void) { bdroid_stub_abort("BM_attribute_stored_in_bmesh_builtin"); }
void bdroid_stub_attr_05(void) __asm__(
    "_ZN7blender3bke11GeometrySet18GatheredAttributes3addENS_9StringRefERKNS0_22AttributeDomainAndTypeE");
void bdroid_stub_attr_05(void) { bdroid_stub_abort("GeometrySet::GatheredAttributes::add"); }
void bdroid_stub_attr_06(void) __asm__("_ZN7blender3bke26cpp_type_to_attribute_typeERKNS_7CPPTypeE");
void bdroid_stub_attr_06(void) { bdroid_stub_abort("cpp_type_to_attribute_type"); }
void bdroid_stub_attr_07(void) __asm__("_ZN7blender3bke29attr_type_to_custom_data_typeENS0_8AttrTypeE");
void bdroid_stub_attr_07(void) { bdroid_stub_abort("attr_type_to_custom_data_type"); }
void bdroid_stub_attr_08(void) __asm__("_ZN7blender3bke29custom_data_type_to_attr_typeENS_15eCustomDataTypeE");
void bdroid_stub_attr_08(void) { bdroid_stub_abort("custom_data_type_to_attr_type"); }

/* --- runtime global do Blender (`Global G`), que o Bdroid não instancia --- */
/* Símbolo de dados: precisa existir como memória zerada. Se algum código vivo
 * ler G.main/G.scene, ele vê NULL — o que é o esperado num app sem .blend. */
char bdroid_stub_global_g[4096] __asm__("_ZN7blender1GE");
