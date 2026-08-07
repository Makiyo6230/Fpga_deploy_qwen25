; ModuleID = 'D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/.autopilot/db/a.g.ld.5.gdce.bc'
source_filename = "llvm-link"
target datalayout = "e-m:e-i64:64-i128:128-i256:256-i512:512-i1024:1024-i2048:2048-i4096:4096-n8:16:32:64-S128-v16:16-v24:32-v32:32-v48:64-v96:128-v192:256-v256:256-v512:512-v1024:1024"
target triple = "fpga64-xilinx-none"

%struct.ap_uint = type { %struct.ap_int_base }
%struct.ap_int_base = type { %struct.ssdm_int }
%struct.ssdm_int = type { i16 }

; Function Attrs: noinline
define void @apatb_rmsnorm_layer0_prefill_ir(%struct.ap_uint* %input, %struct.ap_uint* %weight, %struct.ap_uint* %output, float %eps) local_unnamed_addr #0 {
entry:
  %malloccall = call i8* @malloc(i64 64512)
  %input_copy = bitcast i8* %malloccall to [32256 x i16]*
  %weight_copy = alloca [896 x i16], align 512
  %malloccall1 = call i8* @malloc(i64 64512)
  %output_copy = bitcast i8* %malloccall1 to [32256 x i16]*
  %0 = bitcast %struct.ap_uint* %input to [32256 x %struct.ap_uint]*
  %1 = bitcast %struct.ap_uint* %weight to [896 x %struct.ap_uint]*
  %2 = bitcast %struct.ap_uint* %output to [32256 x %struct.ap_uint]*
  call fastcc void @copy_in([32256 x %struct.ap_uint]* %0, [32256 x i16]* %input_copy, [896 x %struct.ap_uint]* %1, [896 x i16]* nonnull align 512 %weight_copy, [32256 x %struct.ap_uint]* %2, [32256 x i16]* %output_copy)
  %3 = getelementptr [32256 x i16], [32256 x i16]* %input_copy, i32 0, i32 0
  %4 = getelementptr [896 x i16], [896 x i16]* %weight_copy, i32 0, i32 0
  %5 = getelementptr [32256 x i16], [32256 x i16]* %output_copy, i32 0, i32 0
  call void @apatb_rmsnorm_layer0_prefill_hw(i16* %3, i16* %4, i16* %5, float %eps)
  call fastcc void @copy_out([32256 x %struct.ap_uint]* %0, [32256 x i16]* %input_copy, [896 x %struct.ap_uint]* %1, [896 x i16]* nonnull align 512 %weight_copy, [32256 x %struct.ap_uint]* %2, [32256 x i16]* %output_copy)
  call void @free(i8* %malloccall)
  call void @free(i8* %malloccall1)
  ret void
}

declare noalias i8* @malloc(i64) local_unnamed_addr

; Function Attrs: argmemonly noinline
define internal fastcc void @copy_in([32256 x %struct.ap_uint]* readonly, [32256 x i16]* noalias, [896 x %struct.ap_uint]* readonly, [896 x i16]* noalias align 512, [32256 x %struct.ap_uint]* readonly, [32256 x i16]* noalias) unnamed_addr #1 {
entry:
  call fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint([32256 x i16]* %1, [32256 x %struct.ap_uint]* %0)
  call fastcc void @onebyonecpy_hls.p0a896struct.ap_uint.28([896 x i16]* align 512 %3, [896 x %struct.ap_uint]* %2)
  call fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint([32256 x i16]* %5, [32256 x %struct.ap_uint]* %4)
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a896struct.ap_uint([896 x %struct.ap_uint]* noalias, [896 x i16]* noalias readonly align 512) unnamed_addr #2 {
entry:
  %2 = icmp eq [896 x %struct.ap_uint]* %0, null
  %3 = icmp eq [896 x i16]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %dst.addr.0.0.06.gep7 = getelementptr [896 x %struct.ap_uint], [896 x %struct.ap_uint]* %0, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %5 = getelementptr [896 x i16], [896 x i16]* %1, i64 0, i64 %for.loop.idx9
  %6 = load i16, i16* %5, align 2
  store i16 %6, i16* %dst.addr.0.0.06.gep7, align 2
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 896
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @copy_out([32256 x %struct.ap_uint]*, [32256 x i16]* noalias readonly, [896 x %struct.ap_uint]*, [896 x i16]* noalias readonly align 512, [32256 x %struct.ap_uint]*, [32256 x i16]* noalias readonly) unnamed_addr #3 {
entry:
  call fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint.20([32256 x %struct.ap_uint]* %0, [32256 x i16]* %1)
  call fastcc void @onebyonecpy_hls.p0a896struct.ap_uint([896 x %struct.ap_uint]* %2, [896 x i16]* align 512 %3)
  call fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint.20([32256 x %struct.ap_uint]* %4, [32256 x i16]* %5)
  ret void
}

declare void @free(i8*) local_unnamed_addr

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint.20([32256 x %struct.ap_uint]* noalias, [32256 x i16]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [32256 x %struct.ap_uint]* %0, null
  %3 = icmp eq [32256 x i16]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %dst.addr.0.0.06.gep7 = getelementptr [32256 x %struct.ap_uint], [32256 x %struct.ap_uint]* %0, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %5 = getelementptr [32256 x i16], [32256 x i16]* %1, i64 0, i64 %for.loop.idx9
  %6 = load i16, i16* %5, align 2
  store i16 %6, i16* %dst.addr.0.0.06.gep7, align 2
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 32256
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a32256struct.ap_uint([32256 x i16]* noalias, [32256 x %struct.ap_uint]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [32256 x i16]* %0, null
  %3 = icmp eq [32256 x %struct.ap_uint]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %5 = getelementptr [32256 x i16], [32256 x i16]* %0, i64 0, i64 %for.loop.idx9
  %src.addr.0.0.05.gep8 = getelementptr [32256 x %struct.ap_uint], [32256 x %struct.ap_uint]* %1, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %6 = load i16, i16* %src.addr.0.0.05.gep8, align 2
  store i16 %6, i16* %5, align 2
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 32256
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

; Function Attrs: argmemonly noinline
define internal fastcc void @onebyonecpy_hls.p0a896struct.ap_uint.28([896 x i16]* noalias align 512, [896 x %struct.ap_uint]* noalias readonly) unnamed_addr #2 {
entry:
  %2 = icmp eq [896 x i16]* %0, null
  %3 = icmp eq [896 x %struct.ap_uint]* %1, null
  %4 = or i1 %2, %3
  br i1 %4, label %ret, label %copy

copy:                                             ; preds = %entry
  br label %for.loop

for.loop:                                         ; preds = %for.loop, %copy
  %for.loop.idx9 = phi i64 [ 0, %copy ], [ %for.loop.idx.next, %for.loop ]
  %5 = getelementptr [896 x i16], [896 x i16]* %0, i64 0, i64 %for.loop.idx9
  %src.addr.0.0.05.gep8 = getelementptr [896 x %struct.ap_uint], [896 x %struct.ap_uint]* %1, i64 0, i64 %for.loop.idx9, i32 0, i32 0, i32 0
  %6 = load i16, i16* %src.addr.0.0.05.gep8, align 2
  store i16 %6, i16* %5, align 2
  %for.loop.idx.next = add nuw nsw i64 %for.loop.idx9, 1
  %exitcond = icmp ne i64 %for.loop.idx.next, 896
  br i1 %exitcond, label %for.loop, label %ret

ret:                                              ; preds = %for.loop, %entry
  ret void
}

declare void @apatb_rmsnorm_layer0_prefill_hw(i16*, i16*, i16*, float)

define void @rmsnorm_layer0_prefill_hw_stub_wrapper(i16*, i16*, i16*, float) #4 {
entry:
  %malloccall = tail call i8* @malloc(i64 64512)
  %4 = bitcast i8* %malloccall to [32256 x %struct.ap_uint]*
  %5 = alloca [896 x %struct.ap_uint]
  %malloccall1 = tail call i8* @malloc(i64 64512)
  %6 = bitcast i8* %malloccall1 to [32256 x %struct.ap_uint]*
  %7 = bitcast i16* %0 to [32256 x i16]*
  %8 = bitcast i16* %1 to [896 x i16]*
  %9 = bitcast i16* %2 to [32256 x i16]*
  call void @copy_out([32256 x %struct.ap_uint]* %4, [32256 x i16]* %7, [896 x %struct.ap_uint]* %5, [896 x i16]* %8, [32256 x %struct.ap_uint]* %6, [32256 x i16]* %9)
  %10 = bitcast [32256 x %struct.ap_uint]* %4 to %struct.ap_uint*
  %11 = bitcast [896 x %struct.ap_uint]* %5 to %struct.ap_uint*
  %12 = bitcast [32256 x %struct.ap_uint]* %6 to %struct.ap_uint*
  call void @rmsnorm_layer0_prefill_hw_stub(%struct.ap_uint* %10, %struct.ap_uint* %11, %struct.ap_uint* %12, float %3)
  call void @copy_in([32256 x %struct.ap_uint]* %4, [32256 x i16]* %7, [896 x %struct.ap_uint]* %5, [896 x i16]* %8, [32256 x %struct.ap_uint]* %6, [32256 x i16]* %9)
  ret void
}

declare void @rmsnorm_layer0_prefill_hw_stub(%struct.ap_uint*, %struct.ap_uint*, %struct.ap_uint*, float)

attributes #0 = { noinline "fpga.wrapper.func"="wrapper" }
attributes #1 = { argmemonly noinline "fpga.wrapper.func"="copyin" }
attributes #2 = { argmemonly noinline "fpga.wrapper.func"="onebyonecpy_hls" }
attributes #3 = { argmemonly noinline "fpga.wrapper.func"="copyout" }
attributes #4 = { "fpga.wrapper.func"="stub" }

!llvm.dbg.cu = !{}
!llvm.ident = !{!0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0, !0}
!llvm.module.flags = !{!1, !2, !3}
!blackbox_cfg = !{!4}

!0 = !{!"clang version 7.0.0 "}
!1 = !{i32 2, !"Dwarf Version", i32 4}
!2 = !{i32 2, !"Debug Info Version", i32 3}
!3 = !{i32 1, !"wchar_size", i32 4}
!4 = !{}
