; ModuleID = 'D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/hls/build/token_embedding_export/solution1/.autopilot/db/a.g.ld.5.gdce.bc'
source_filename = "llvm-link"
target datalayout = "e-m:e-i64:64-i128:128-i256:256-i512:512-i1024:1024-i2048:2048-i4096:4096-n8:16:32:64-S128-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024"
target triple = "fpga64-xilinx-none"

%struct.ap_int = type { %struct.ap_int_base }
%struct.ap_int_base = type { %struct.ssdm_int }
%struct.ssdm_int = type { i32 }

; Function Attrs: noinline
define void @apatb_token_embedding_ir(%struct.ap_int* %input_ids, half* %embedding_table, half* %output, i32 %token_count, i32 %hidden_size, i32 %vocab_size, %struct.ap_int* %status) local_unnamed_addr #0 {
entry:
  %input_ids_copy = alloca [36 x i32], align 512
  %malloccall = tail call i8* @malloc(i64 272269312)
  %embedding_table_copy = bitcast i8* %malloccall to [136134656 x half]*
  %malloccall1 = tail call i8* @malloc(i64 64512)
  %output_copy = bitcast i8* %malloccall1 to [32256 x half]*
  %status_copy2 = alloca %struct.ap_int, align 512
  %0 = bitcast %struct.ap_int* %input_ids to [36 x %struct.ap_int]*
  %1 = bitcast half* %embedding_table to [136134656 x half]*
  %2 = bitcast half* %output to [32256 x half]*
  call fastcc void @copy_in([36 x %struct.ap_int]* %0, [36 x i32]* nonnull align 512 %input_ids_copy, [136134656 x half]* %1, [136134656 x half]* %embedding_table_copy, [32256 x half]* %2, [32256 x half]* %output_copy, %struct.ap_int* %status, %struct.ap_int* nonnull align 512 %status_copy2)
  %3 = getelementptr [36 x i32], [36 x i32]* %input_ids_copy, i32 0, i32 0
  %4 = getelementptr inbounds [136134656 x half], [136134656 x half]* %embedding_table_copy, i32 0, i32 0
  %5 = getelementptr inbounds [32256 x half], [32256 x half]* %output_copy, i32 0, i32 0
  call void @apatb_token_embedding_hw(i32* %3, half* %4, half* %5, i32 %token_count, i32 %hidden_size, i32 %vocab_size, %struct.ap_int* %status_copy2)
  call fastcc void @copy_out([36 x %struct.ap_int]* %0, [36 x i32]* nonnull align 512 %input_ids_copy, [136134656 x half]* %1, [136134656 x half]* %embedding_table_copy, [32256 x half]* %2, [32256 x half]* %output_copy, %struct.ap_int* %status, %struct.ap_int* nonnull align 512 %status_copy2)
  tail call void @free(i8* %malloccall)
  tail call void @free(i8* %malloccall1)
  ret void
}

declare noalias i8* @malloc(i64) local_unnamed_addr

; Function Attrs: argmemonly noinline
define internal fastcc void @copy_in([36 x %struct.ap_int]* readonly, [36 x i32]* noalias align 512, [136134656 x half]* readonly, [136134656 x half]* noalias, [32256 x half]* readonly, [32256 x half]* noalias, %struct.ap_int* readonly, %struct.ap_int* noalias align 512) unnamed_addr #1 {
entry:
  call fastcc void @onebyonecpy_hls.p0a36struct.ap_int([36 x i32]* align 512 %1, [36 x %struct.ap_int]* %0)
  call fastcc void @onebyonecpy_hls.p0a136134656f16([136134656 x half]* %3, [136134656 x half]* %2)
  call fastcc void @onebyonecpy_hls.p0a32256f16([32256 x half]* %5, [32256 x half]* %4)
  call fastcc void @onebyonecpy_hls.p0struct.ap_int(%struct.ap_int* align 512 %7, %struct.ap_int* %6)
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a36struct.ap_int([36 x i32]* noalias align 512, [36 x %struct.ap_int]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [36 x i32]* %0, null
  %3 = icmp eq [36 x %struct.ap_int]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %5 = getelementptr [36 x i32], [36 x i32]* %0, i64 0, i64 %for.loop.idx9
  %src.addr.0.0.05.gep8 = getelementptr [36 x %struct.ap_int], [36 x %struct.ap_int]* %1, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %6 = load i32, i32* %src.addr.0.0.05.gep8, align 4
  store i32 %6, i32* %5, align 4
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 36
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly nounwind
declare void @llvm.memcpy.p0i8.p0i8.i64(i8* nocapture writeonly, i8* nocapture readonly, i64, i1) #3

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a136134656f16([136134656 x half]* noalias, [136134656 x half]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [136134656 x half]* %0, null
  %3 = icmp eq [136134656 x half]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx3 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %dst.addr.gep1 = getelementptr [136134656 x half], [136134656 x half]* %0, i64 0, i64 %for.loop.idx3
  %5 = bitcast half* %dst.addr.gep1 to i8*
  %src.addr.gep2 = getelementptr [136134656 x half], [136134656 x half]* %1, i64 0, i64 %for.loop.idx3
  %6 = bitcast half* %src.addr.gep2 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 1 %5, i8* align 1 %6, i64 2, i1 false)
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx3, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 136134656
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a32256f16([32256 x half]* noalias, [32256 x half]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [32256 x half]* %0, null
  %3 = icmp eq [32256 x half]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx3 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %dst.addr.gep1 = getelementptr [32256 x half], [32256 x half]* %0, i64 0, i64 %for.loop.idx3
  %5 = bitcast half* %dst.addr.gep1 to i8*
  %src.addr.gep2 = getelementptr [32256 x half], [32256 x half]* %1, i64 0, i64 %for.loop.idx3
  %6 = bitcast half* %src.addr.gep2 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 1 %5, i8* align 1 %6, i64 2, i1 false)
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx3, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 32256
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0struct.ap_int(%struct.ap_int* noalias align 512, %struct.ap_int* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq %struct.ap_int* %0, null
  %3 = icmp eq %struct.ap_int* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  %5 = bitcast %struct.ap_int* %0 to i8*
  %6 = bitcast %struct.ap_int* %1 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 1 %5, i8* align 1 %6, i64 4, i1 false)
  br label %ret

ret:                                              ; preds = %copy, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @copy_out([36 x %struct.ap_int]*, [36 x i32]* noalias readonly align 512, [136134656 x half]*, [136134656 x half]* noalias readonly, [32256 x half]*, [32256 x half]* noalias readonly, %struct.ap_int*, %struct.ap_int* noalias readonly align 512) unnamed_addr #4 {
entry:
  call fastcc void @onebyonecpy_hls.p0a36struct.ap_int.5([36 x %struct.ap_int]* %0, [36 x i32]* align 512 %1)
  call fastcc void @onebyonecpy_hls.p0a136134656f16([136134656 x half]* %2, [136134656 x half]* %3)
  call fastcc void @onebyonecpy_hls.p0a32256f16([32256 x half]* %4, [32256 x half]* %5)
  call fastcc void @onebyonecpy_hls.p0struct.ap_int(%struct.ap_int* %6, %struct.ap_int* align 512 %7)
  ret void
}

declare void @free(i8*) local_unnamed_addr

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a36struct.ap_int.5([36 x %struct.ap_int]* noalias, [36 x i32]* noalias readonly align 512) unnamed_addr #2 {
entry:
  %2 = icmp eq [36 x %struct.ap_int]* %0, null
  %3 = icmp eq [36 x i32]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %dst.addr.0.0.06.gep7 = getelementptr [36 x %struct.ap_int], [36 x %struct.ap_int]* %0, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %5 = getelementptr [36 x i32], [36 x i32]* %1, i64 0, i64 %for.loop.idx9
  %6 = load i32, i32* %5, align 4
  store i32 %6, i32* %dst.addr.0.0.06.gep7, align 4
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 36
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

declare void @apatb_token_embedding_hw(i32*, half*, half*, i32, i32, i32, %struct.ap_int*)

define void @token_embedding_hw_stub_wrapper(i32*, half*, half*, i32, i32, i32, %struct.ap_int*) #5 {
entry:
  %7 = alloca [36 x %struct.ap_int]
  %8 = bitcast i32* %0 to [36 x i32]*
  %9 = bitcast half* %1 to [136134656 x half]*
  %10 = bitcast half* %2 to [32256 x half]*
  call void @copy_out([36 x %struct.ap_int]* %7, [36 x i32]* %8, [136134656 x half]* null, [136134656 x half]* %9, [32256 x half]* null, [32256 x half]* %10, %struct.ap_int* null, %struct.ap_int* %6)
  %11 = bitcast [36 x %struct.ap_int]* %7 to %struct.ap_int*
  %12 = bitcast [136134656 x half]* %9 to half*
  %13 = bitcast [32256 x half]* %10 to half*
  call void @token_embedding_hw_stub(%struct.ap_int* %11, half* %12, half* %13, i32 %3, i32 %4, i32 %5, %struct.ap_int* %6)
  call void @copy_in([36 x %struct.ap_int]* %7, [36 x i32]* %8, [136134656 x half]* null, [136134656 x half]* %9, [32256 x half]* null, [32256 x half]* %10, %struct.ap_int* null, %struct.ap_int* %6)
  ret void
}

declare void @token_embedding_hw_stub(%struct.ap_int*, half*, half*, i32, i32, i32, %struct.ap_int*)

attributes #0 = { noinline "fpga.wrapper.func"="wrapper" }
attributes #1 = { argmemonly noinline "fpga.wrapper.func"="copyin" }
attributes #2 = { argmemonly noinline "fpga.wrapper.func"="onebyonecpy_hls" }
attributes #3 = { argmemonly nounwind }
attributes #4 = { argmemonly noinline "fpga.wrapper.func"="copyout" }
attributes #5 = { "fpga.wrapper.func"="stub" }

!llvm.dbg.cu = !{}
!llvm.ident = !{!0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0}
!llvm.module.flags = !{!1, !2, !3}
!blackbox_cfg = !{!4}

!0 = !{!"clang version 7.0.0 "}
!1 = !{i32 2, !"Dwarf Version", i32 4}
!2 = !{i32 2, !"Debug Info Version", i32 3}
!3 = !{i32 1, !"wchar_size", i32 4}
!4 = !{}
