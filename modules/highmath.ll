; ModuleID = 'highmath.ys'
source_filename = "highmath.ys"

%EnvArgs = type { i32, %Vec }
%Vec = type { ptr, i32, i32, i32, i32 }
%String = type { ptr, i32, i1 }
%Color256 = type { i32, i32, i32, i32 }
%Color = type { double, double, double, double }

@llvm.global_ctors = appending global [1 x { i32, ptr, ptr }] [{ i32, ptr, ptr } { i32 65535, ptr @__yshidden_global_init_block__, ptr null }]
@ERR = external global i32
@FAIL = external global i32
@ITERATION_END = external global i32
@NOT_FOUND = external global i32
@OK = external global i32
@ZERO = external global i32
@.str = private unnamed_addr global [35 x i8] c"ERROR: ln(x) undefined for x <= 0\0A\00", align 1
@.str.1 = private unnamed_addr global [22 x i8] c"ERROR: undefined tan\0A\00", align 1
@.str.2 = private unnamed_addr global [22 x i8] c"ERROR: undefined sin\0A\00", align 1
@.str.3 = private unnamed_addr global [22 x i8] c"ERROR: undefined cos\0A\00", align 1
@.str.4 = private unnamed_addr global [22 x i8] c"ERROR: undefined tan\0A\00", align 1

define internal void @__yshidden_global_init_block__() #0 {
__yshidden_global_init_block__:
  %__yshidden_global_init_block__1 = alloca i8, align 1
  ret void
}

declare ptr @"fmt$MODstd"(ptr, ...)

declare void @"print$MODstd"(ptr, ...)

declare void @"println$MODstd"(ptr, ...)

declare void @"printf$MODstd"(ptr, ...)

declare ptr @"scani$MODstd"()

declare ptr @"ask$MODstd"(ptr, ...)

declare i32 @"is_int$MODstd"(ptr)

declare i32 @"is_decimal$MODstd"(ptr)

declare i32 @"is_num$MODstd"(ptr)

declare void @"waitk$MODstd"()

declare void @"cls$MODstd"()

declare i32 @"system$MODstd"(ptr)

declare void @"termc$MODstd"(i32)

declare i32 @"randi$MODstd"(i32, i32)

declare double @"randf$MODstd"(double, double, i32)

declare i32 @"sleep$MODstd"(double)

declare void @"write$MODstd"(i32, ptr, i32)

declare void @"putchar$MODstd"(ptr)

declare void @"perror$MODstd"(ptr, ...)

declare void @"panic$MODstd"(ptr)

declare void @"cuspanic$MODstd"(ptr, i32)

declare ptr @"args$MODstd"(i32, ptr)

declare void @"free_args$MODstd"(ptr)

declare ptr @"malloc$MODstd"(i32)

declare ptr @"calloc$MODstd"(i32, i32)

declare void @"free$MODstd"(ptr)

declare ptr @"realloc$MODstd"(ptr, i32)

declare ptr @"sprintf$MODstd"(ptr, ptr, ...)

declare ptr @"snprintf$MODstd"(ptr, i32, ptr, ...)

declare ptr @"asprintf$MODstd"(ptr, ptr, ...)

declare ptr @"format$MODstd"(ptr, ...)

declare ptr @"bufformat$MODstd"(ptr, ...)

declare void @"exit$MODstd"(i32)

declare void @"new$MODEnvArgs"(ptr sret(%EnvArgs) align 8, i32, ptr)

declare %String @"get_arg$MODEnvArgs"(ptr)

declare %String @"iterate$MODEnvArgs"(ptr, ptr)

declare void @"destroy$MODEnvArgs"(ptr)

declare double @"sqrt$MODmath"(double) #0

define double @"pow$MODmath"(double %base, i32 %exponent) #0 {
"pow$MODmath":
  %i11 = alloca i32, align 4
  %i = alloca i32, align 4
  %result = alloca double, align 8
  %ret = alloca double, align 8
  %"pow$MODmath1" = alloca i8, align 1
  %base_local = alloca double, align 8
  store double %base, ptr %base_local, align 8
  %exponent_local = alloca i32, align 4
  store i32 %exponent, ptr %exponent_local, align 4
  store double 1.000000e+00, ptr %result, align 8
  %exponent2 = load i32, ptr %exponent_local, align 4
  %seq = icmp eq i32 %exponent2, 0
  %cmp = zext i1 %seq to i32
  %if_cond = icmp ne i32 %cmp, 0
  br i1 %if_cond, label %if_0, label %else_0

endif_0:                                          ; preds = %else_0, %if_0
  %exponent3 = load i32, ptr %exponent_local, align 4
  %sgt = icmp sgt i32 %exponent3, 0
  %gt = zext i1 %sgt to i32
  %if_cond4 = icmp ne i32 %gt, 0
  br i1 %if_cond4, label %if_1, label %else_1

else_0:                                           ; preds = %"pow$MODmath"
  br label %endif_0

if_0:                                             ; preds = %"pow$MODmath"
  store double 0.000000e+00, ptr %ret, align 8
  br label %"pow$MODmath25"
  br label %endif_0

endif_1:                                          ; preds = %for_end_2, %for_end_1
  %result24 = load double, ptr %result, align 8
  store double %result24, ptr %ret, align 8
  br label %"pow$MODmath25"

else_1:                                           ; preds = %endif_0
  store i32 0, ptr %i11, align 4
  br label %for_start_2

if_1:                                             ; preds = %endif_0
  store i32 0, ptr %i, align 4
  br label %for_start_1

for_start_1:                                      ; preds = %for_update_1, %if_1
  %i5 = load i32, ptr %i, align 4
  %exponent6 = load i32, ptr %exponent_local, align 4
  %slt = icmp slt i32 %i5, %exponent6
  %lt = zext i1 %slt to i32
  %for_cond = icmp ne i32 %lt, 0
  br i1 %for_cond, label %for_body_1, label %for_end_1

for_body_1:                                       ; preds = %for_start_1
  %base7 = load double, ptr %base_local, align 8
  %result8 = load double, ptr %result, align 8
  %base9 = load double, ptr %base_local, align 8
  %fmul = fmul double %result8, %base9
  store double %fmul, ptr %result, align 8
  br label %for_update_1

for_update_1:                                     ; preds = %for_body_1
  %i10 = load i32, ptr %i, align 4
  %add = add i32 %i10, 1
  store i32 %add, ptr %i, align 4
  br label %for_start_1

for_end_1:                                        ; preds = %for_start_1
  br label %endif_1

for_start_2:                                      ; preds = %for_update_2, %else_1
  %i12 = load i32, ptr %i11, align 4
  %exponent13 = load i32, ptr %exponent_local, align 4
  %neg = sub i32 0, %exponent13
  %slt14 = icmp slt i32 %i12, %neg
  %lt15 = zext i1 %slt14 to i32
  %for_cond16 = icmp ne i32 %lt15, 0
  br i1 %for_cond16, label %for_body_2, label %for_end_2

for_body_2:                                       ; preds = %for_start_2
  %base17 = load double, ptr %base_local, align 8
  %result18 = load double, ptr %result, align 8
  %base19 = load double, ptr %base_local, align 8
  %fmul20 = fmul double %result18, %base19
  store double %fmul20, ptr %result, align 8
  br label %for_update_2

for_update_2:                                     ; preds = %for_body_2
  %i21 = load i32, ptr %i11, align 4
  %add22 = add i32 %i21, 1
  store i32 %add22, ptr %i11, align 4
  br label %for_start_2

for_end_2:                                        ; preds = %for_start_2
  %result23 = load double, ptr %result, align 8
  %fdiv = fdiv double 1.000000e+00, %result23
  store double %fdiv, ptr %result, align 8
  br label %endif_1

"pow$MODmath25":                                  ; preds = %endif_1, %if_0
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"ln$MODmath"(double %x) #0 {
"ln$MODmath":
  %k = alloca i32, align 4
  %term = alloca double, align 8
  %result = alloca double, align 8
  %y2 = alloca double, align 8
  %y = alloca double, align 8
  %a = alloca double, align 8
  %n = alloca i32, align 4
  %LN2 = alloca double, align 8
  %ret = alloca double, align 8
  %"ln$MODmath1" = alloca i8, align 1
  %x_local = alloca double, align 8
  store double %x, ptr %x_local, align 8
  %x2 = load double, ptr %x_local, align 8
  %ule = fcmp ule double %x2, 0.000000e+00
  %le = zext i1 %ule to i32
  %if_cond = icmp ne i32 %le, 0
  br i1 %if_cond, label %if_2, label %else_2

endif_2:                                          ; preds = %else_2, %if_2
  store double 0x3FE62E4300000000, ptr %LN2, align 8
  store i32 0, ptr %n, align 4
  %x3 = load double, ptr %x_local, align 8
  store double %x3, ptr %a, align 8
  br label %while_1_start

else_2:                                           ; preds = %"ln$MODmath"
  br label %endif_2

if_2:                                             ; preds = %"ln$MODmath"
  call void (ptr, ...) @"perror$MODstd"(ptr @.str)
  store double 0.000000e+00, ptr %ret, align 8
  br label %"ln$MODmath45"
  br label %endif_2

while_1_start:                                    ; preds = %while_1_body, %endif_2
  %a4 = load double, ptr %a, align 8
  %fgt = fcmp ugt double %a4, 1.500000e+00
  %gt = zext i1 %fgt to i32
  %while_cond = icmp ne i32 %gt, 0
  br i1 %while_cond, label %while_1_body, label %while_1_end

while_1_body:                                     ; preds = %while_1_start
  %a5 = load double, ptr %a, align 8
  %fdiv = fdiv double %a5, 2.000000e+00
  store double %fdiv, ptr %a, align 8
  %n6 = load i32, ptr %n, align 4
  %add = add i32 %n6, 1
  store i32 %add, ptr %n, align 4
  br label %while_1_start

while_1_end:                                      ; preds = %while_1_start
  br label %while_2_start

while_2_start:                                    ; preds = %while_2_body, %while_1_end
  %a7 = load double, ptr %a, align 8
  %ult = fcmp ult double %a7, 5.000000e-01
  %lt = zext i1 %ult to i32
  %while_cond8 = icmp ne i32 %lt, 0
  br i1 %while_cond8, label %while_2_body, label %while_2_end

while_2_body:                                     ; preds = %while_2_start
  %a9 = load double, ptr %a, align 8
  %fmul = fmul double %a9, 2.000000e+00
  store double %fmul, ptr %a, align 8
  %n10 = load i32, ptr %n, align 4
  %sub = sub i32 %n10, 1
  store i32 %sub, ptr %n, align 4
  br label %while_2_start

while_2_end:                                      ; preds = %while_2_start
  %a11 = load double, ptr %a, align 8
  %fsub = fsub double %a11, 1.000000e+00
  %a12 = load double, ptr %a, align 8
  %faddtmp = fadd double %a12, 1.000000e+00
  %fdiv13 = fdiv double %fsub, %faddtmp
  store double %fdiv13, ptr %y, align 8
  %y14 = load double, ptr %y, align 8
  %y15 = load double, ptr %y, align 8
  %fmul16 = fmul double %y14, %y15
  store double %fmul16, ptr %y2, align 8
  store double 0.000000e+00, ptr %result, align 8
  %y17 = load double, ptr %y, align 8
  store double %y17, ptr %term, align 8
  store i32 1, ptr %k, align 4
  br label %for_start_3

for_start_3:                                      ; preds = %for_update_3, %while_2_end
  %k18 = load i32, ptr %k, align 4
  %sle = icmp sle i32 %k18, 50
  %le19 = zext i1 %sle to i32
  %for_cond = icmp ne i32 %le19, 0
  br i1 %for_cond, label %for_body_3, label %for_end_3

for_body_3:                                       ; preds = %for_start_3
  %term20 = load double, ptr %term, align 8
  %k21 = load i32, ptr %k, align 4
  %f_rhs = sitofp i32 %k21 to double
  %fmul22 = fmul double 2.000000e+00, %f_rhs
  %fsub23 = fsub double %fmul22, 1.000000e+00
  %fdiv24 = fdiv double %term20, %fsub23
  %result25 = load double, ptr %result, align 8
  %term26 = load double, ptr %term, align 8
  %k27 = load i32, ptr %k, align 4
  %f_rhs28 = sitofp i32 %k27 to double
  %fmul29 = fmul double 2.000000e+00, %f_rhs28
  %fsub30 = fsub double %fmul29, 1.000000e+00
  %fdiv31 = fdiv double %term26, %fsub30
  %faddtmp32 = fadd double %result25, %fdiv31
  store double %faddtmp32, ptr %result, align 8
  %y233 = load double, ptr %y2, align 8
  %term34 = load double, ptr %term, align 8
  %y235 = load double, ptr %y2, align 8
  %fmul36 = fmul double %term34, %y235
  store double %fmul36, ptr %term, align 8
  br label %for_update_3

for_update_3:                                     ; preds = %for_body_3
  %k37 = load i32, ptr %k, align 4
  %add38 = add i32 %k37, 1
  store i32 %add38, ptr %k, align 4
  br label %for_start_3

for_end_3:                                        ; preds = %for_start_3
  %result39 = load double, ptr %result, align 8
  %fmul40 = fmul double 2.000000e+00, %result39
  %n41 = load i32, ptr %n, align 4
  %LN242 = load double, ptr %LN2, align 8
  %f_lhs = sitofp i32 %n41 to double
  %fmul43 = fmul double %f_lhs, %LN242
  %faddtmp44 = fadd double %fmul40, %fmul43
  store double %faddtmp44, ptr %ret, align 8
  br label %"ln$MODmath45"

"ln$MODmath45":                                   ; preds = %for_end_3, %if_2
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"log$MODmath"(double %x, double %base) #0 {
"log$MODmath":
  %ret = alloca double, align 8
  %"log$MODmath1" = alloca i8, align 1
  %x_local = alloca double, align 8
  store double %x, ptr %x_local, align 8
  %base_local = alloca double, align 8
  store double %base, ptr %base_local, align 8
  %x2 = load double, ptr %x_local, align 8
  %"ln$MODmath_ret" = call double @"ln$MODmath"(double %x2)
  %base3 = load double, ptr %base_local, align 8
  %"ln$MODmath_ret4" = call double @"ln$MODmath"(double %base3)
  %fdiv = fdiv double %"ln$MODmath_ret", %"ln$MODmath_ret4"
  store double %fdiv, ptr %ret, align 8
  br label %"log$MODmath5"

"log$MODmath5":                                   ; preds = %"log$MODmath"
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"log10$MODmath"(double %x) #0 {
"log10$MODmath":
  %ret = alloca double, align 8
  %"log10$MODmath1" = alloca i8, align 1
  %x_local = alloca double, align 8
  store double %x, ptr %x_local, align 8
  %x2 = load double, ptr %x_local, align 8
  %"log$MODmath_ret" = call double @"log$MODmath"(double %x2, i32 10)
  store double %"log$MODmath_ret", ptr %ret, align 8
  br label %"log10$MODmath3"

"log10$MODmath3":                                 ; preds = %"log10$MODmath"
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define i32 @"fact$MODmath"(i32 %x) #0 {
"fact$MODmath":
  %i = alloca i32, align 4
  %result = alloca i32, align 4
  %ret = alloca i32, align 4
  %"fact$MODmath1" = alloca i8, align 1
  %x_local = alloca i32, align 4
  store i32 %x, ptr %x_local, align 4
  store i32 1, ptr %result, align 4
  %x2 = load i32, ptr %x_local, align 4
  store i32 %x2, ptr %i, align 4
  br label %for_start_4

for_start_4:                                      ; preds = %for_update_4, %"fact$MODmath"
  %i3 = load i32, ptr %i, align 4
  %sge = icmp sge i32 %i3, 1
  %ge = zext i1 %sge to i32
  %for_cond = icmp ne i32 %ge, 0
  br i1 %for_cond, label %for_body_4, label %for_end_4

for_body_4:                                       ; preds = %for_start_4
  %i4 = load i32, ptr %i, align 4
  %result5 = load i32, ptr %result, align 4
  %i6 = load i32, ptr %i, align 4
  %mul = mul i32 %result5, %i6
  store i32 %mul, ptr %result, align 4
  br label %for_update_4

for_update_4:                                     ; preds = %for_body_4
  %i7 = load i32, ptr %i, align 4
  %sub = sub i32 %i7, 1
  store i32 %sub, ptr %i, align 4
  br label %for_start_4

for_end_4:                                        ; preds = %for_start_4
  %result8 = load i32, ptr %result, align 4
  store i32 %result8, ptr %ret, align 4
  br label %"fact$MODmath9"

"fact$MODmath9":                                  ; preds = %for_end_4
  %ret_load = load i32, ptr %ret, align 4
  ret i32 %ret_load
}

define double @"factd$MODmath"(i32 %x) #0 {
"factd$MODmath":
  %i = alloca i32, align 4
  %result = alloca double, align 8
  %ret = alloca double, align 8
  %"factd$MODmath1" = alloca i8, align 1
  %x_local = alloca i32, align 4
  store i32 %x, ptr %x_local, align 4
  store double 1.000000e+00, ptr %result, align 8
  %x2 = load i32, ptr %x_local, align 4
  store i32 %x2, ptr %i, align 4
  br label %for_start_5

for_start_5:                                      ; preds = %for_update_5, %"factd$MODmath"
  %i3 = load i32, ptr %i, align 4
  %sge = icmp sge i32 %i3, 1
  %ge = zext i1 %sge to i32
  %for_cond = icmp ne i32 %ge, 0
  br i1 %for_cond, label %for_body_5, label %for_end_5

for_body_5:                                       ; preds = %for_start_5
  %i4 = load i32, ptr %i, align 4
  %result5 = load double, ptr %result, align 8
  %i6 = load i32, ptr %i, align 4
  %f_rhs = sitofp i32 %i6 to double
  %fmul = fmul double %result5, %f_rhs
  store double %fmul, ptr %result, align 8
  br label %for_update_5

for_update_5:                                     ; preds = %for_body_5
  %i7 = load i32, ptr %i, align 4
  %sub = sub i32 %i7, 1
  store i32 %sub, ptr %i, align 4
  br label %for_start_5

for_end_5:                                        ; preds = %for_start_5
  %result8 = load double, ptr %result, align 8
  store double %result8, ptr %ret, align 8
  br label %"factd$MODmath9"

"factd$MODmath9":                                 ; preds = %for_end_5
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"sin$MODmath"(double %angle) #0 {
"sin$MODmath":
  %denom = alloca double, align 8
  %n = alloca double, align 8
  %term = alloca double, align 8
  %result = alloca double, align 8
  %ret = alloca double, align 8
  %"sin$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  store double 0.000000e+00, ptr %result, align 8
  %angle2 = load double, ptr %angle_local, align 8
  store double %angle2, ptr %term, align 8
  store double 0.000000e+00, ptr %n, align 8
  br label %while_3_start

while_3_start:                                    ; preds = %while_3_body, %"sin$MODmath"
  %n3 = load double, ptr %n, align 8
  %ult = fcmp ult double %n3, 1.500000e+01
  %lt = zext i1 %ult to i32
  %while_cond = icmp ne i32 %lt, 0
  br i1 %while_cond, label %while_3_body, label %while_3_end

while_3_body:                                     ; preds = %while_3_start
  %term4 = load double, ptr %term, align 8
  %result5 = load double, ptr %result, align 8
  %term6 = load double, ptr %term, align 8
  %faddtmp = fadd double %result5, %term6
  store double %faddtmp, ptr %result, align 8
  %n7 = load double, ptr %n, align 8
  %fmul = fmul double 2.000000e+00, %n7
  %faddtmp8 = fadd double %fmul, 2.000000e+00
  %n9 = load double, ptr %n, align 8
  %fmul10 = fmul double 2.000000e+00, %n9
  %faddtmp11 = fadd double %fmul10, 3.000000e+00
  %fmul12 = fmul double %faddtmp8, %faddtmp11
  store double %fmul12, ptr %denom, align 8
  %angle13 = load double, ptr %angle_local, align 8
  %fmul14 = fmul double -1.000000e+00, %angle13
  %angle15 = load double, ptr %angle_local, align 8
  %fmul16 = fmul double %fmul14, %angle15
  %denom17 = load double, ptr %denom, align 8
  %fdiv = fdiv double %fmul16, %denom17
  %term18 = load double, ptr %term, align 8
  %angle19 = load double, ptr %angle_local, align 8
  %fmul20 = fmul double -1.000000e+00, %angle19
  %angle21 = load double, ptr %angle_local, align 8
  %fmul22 = fmul double %fmul20, %angle21
  %denom23 = load double, ptr %denom, align 8
  %fdiv24 = fdiv double %fmul22, %denom23
  %fmul25 = fmul double %term18, %fdiv24
  store double %fmul25, ptr %term, align 8
  %n26 = load double, ptr %n, align 8
  %faddtmp27 = fadd double %n26, 1.000000e+00
  store double %faddtmp27, ptr %n, align 8
  br label %while_3_start

while_3_end:                                      ; preds = %while_3_start
  %result28 = load double, ptr %result, align 8
  store double %result28, ptr %ret, align 8
  br label %"sin$MODmath29"

"sin$MODmath29":                                  ; preds = %while_3_end
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"cos$MODmath"(double %angle) #0 {
"cos$MODmath":
  %frac = alloca double, align 8
  %denom = alloca double, align 8
  %n = alloca double, align 8
  %term = alloca double, align 8
  %result = alloca double, align 8
  %ret = alloca double, align 8
  %"cos$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  store double 0.000000e+00, ptr %result, align 8
  store double 1.000000e+00, ptr %term, align 8
  store double 0.000000e+00, ptr %n, align 8
  br label %while_4_start

while_4_start:                                    ; preds = %while_4_body, %"cos$MODmath"
  %n2 = load double, ptr %n, align 8
  %ult = fcmp ult double %n2, 1.500000e+01
  %lt = zext i1 %ult to i32
  %while_cond = icmp ne i32 %lt, 0
  br i1 %while_cond, label %while_4_body, label %while_4_end

while_4_body:                                     ; preds = %while_4_start
  %term3 = load double, ptr %term, align 8
  %result4 = load double, ptr %result, align 8
  %term5 = load double, ptr %term, align 8
  %faddtmp = fadd double %result4, %term5
  store double %faddtmp, ptr %result, align 8
  %n6 = load double, ptr %n, align 8
  %fmul = fmul double 2.000000e+00, %n6
  %faddtmp7 = fadd double %fmul, 1.000000e+00
  %n8 = load double, ptr %n, align 8
  %fmul9 = fmul double 2.000000e+00, %n8
  %faddtmp10 = fadd double %fmul9, 2.000000e+00
  %fmul11 = fmul double %faddtmp7, %faddtmp10
  store double %fmul11, ptr %denom, align 8
  %angle12 = load double, ptr %angle_local, align 8
  %fmul13 = fmul double -1.000000e+00, %angle12
  %angle14 = load double, ptr %angle_local, align 8
  %fmul15 = fmul double %fmul13, %angle14
  %denom16 = load double, ptr %denom, align 8
  %fdiv = fdiv double %fmul15, %denom16
  store double %fdiv, ptr %frac, align 8
  %frac17 = load double, ptr %frac, align 8
  %term18 = load double, ptr %term, align 8
  %frac19 = load double, ptr %frac, align 8
  %fmul20 = fmul double %term18, %frac19
  store double %fmul20, ptr %term, align 8
  %n21 = load double, ptr %n, align 8
  %faddtmp22 = fadd double %n21, 1.000000e+00
  store double %faddtmp22, ptr %n, align 8
  br label %while_4_start

while_4_end:                                      ; preds = %while_4_start
  %result23 = load double, ptr %result, align 8
  store double %result23, ptr %ret, align 8
  br label %"cos$MODmath24"

"cos$MODmath24":                                  ; preds = %while_4_end
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"tan$MODmath"(double %angle) #0 {
"tan$MODmath":
  %c = alloca double, align 8
  %s = alloca double, align 8
  %ret = alloca double, align 8
  %"tan$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  %angle2 = load double, ptr %angle_local, align 8
  %"sin$MODmath_ret" = call double @"sin$MODmath"(double %angle2)
  store double %"sin$MODmath_ret", ptr %s, align 8
  %angle3 = load double, ptr %angle_local, align 8
  %"cos$MODmath_ret" = call double @"cos$MODmath"(double %angle3)
  store double %"cos$MODmath_ret", ptr %c, align 8
  %c4 = load double, ptr %c, align 8
  %ueq = fcmp ueq double %c4, 0.000000e+00
  %cmp = zext i1 %ueq to i32
  %if_cond = icmp ne i32 %cmp, 0
  br i1 %if_cond, label %if_3, label %else_3

endif_3:                                          ; preds = %else_3, %if_3
  %s5 = load double, ptr %s, align 8
  %c6 = load double, ptr %c, align 8
  %fdiv = fdiv double %s5, %c6
  store double %fdiv, ptr %ret, align 8
  br label %"tan$MODmath7"

else_3:                                           ; preds = %"tan$MODmath"
  br label %endif_3

if_3:                                             ; preds = %"tan$MODmath"
  call void (ptr, ...) @"perror$MODstd"(ptr @.str.1)
  store double 0.000000e+00, ptr %ret, align 8
  br label %"tan$MODmath7"
  br label %endif_3

"tan$MODmath7":                                   ; preds = %endif_3, %if_3
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"cosec$MODmath"(double %angle) #0 {
"cosec$MODmath":
  %s = alloca double, align 8
  %ret = alloca double, align 8
  %"cosec$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  %angle2 = load double, ptr %angle_local, align 8
  %"sin$MODmath_ret" = call double @"sin$MODmath"(double %angle2)
  store double %"sin$MODmath_ret", ptr %s, align 8
  %s3 = load double, ptr %s, align 8
  %ueq = fcmp ueq double %s3, 0.000000e+00
  %cmp = zext i1 %ueq to i32
  %if_cond = icmp ne i32 %cmp, 0
  br i1 %if_cond, label %if_4, label %else_4

endif_4:                                          ; preds = %else_4, %if_4
  %s4 = load double, ptr %s, align 8
  %fdiv = fdiv double 1.000000e+00, %s4
  store double %fdiv, ptr %ret, align 8
  br label %"cosec$MODmath5"

else_4:                                           ; preds = %"cosec$MODmath"
  br label %endif_4

if_4:                                             ; preds = %"cosec$MODmath"
  call void (ptr, ...) @"perror$MODstd"(ptr @.str.2)
  store double 0.000000e+00, ptr %ret, align 8
  br label %"cosec$MODmath5"
  br label %endif_4

"cosec$MODmath5":                                 ; preds = %endif_4, %if_4
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"sec$MODmath"(double %angle) #0 {
"sec$MODmath":
  %c = alloca double, align 8
  %ret = alloca double, align 8
  %"sec$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  %angle2 = load double, ptr %angle_local, align 8
  %"cos$MODmath_ret" = call double @"cos$MODmath"(double %angle2)
  store double %"cos$MODmath_ret", ptr %c, align 8
  %c3 = load double, ptr %c, align 8
  %ueq = fcmp ueq double %c3, 0.000000e+00
  %cmp = zext i1 %ueq to i32
  %if_cond = icmp ne i32 %cmp, 0
  br i1 %if_cond, label %if_5, label %else_5

endif_5:                                          ; preds = %else_5, %if_5
  %c4 = load double, ptr %c, align 8
  %fdiv = fdiv double 1.000000e+00, %c4
  store double %fdiv, ptr %ret, align 8
  br label %"sec$MODmath5"

else_5:                                           ; preds = %"sec$MODmath"
  br label %endif_5

if_5:                                             ; preds = %"sec$MODmath"
  call void (ptr, ...) @"perror$MODstd"(ptr @.str.3)
  store double 0.000000e+00, ptr %ret, align 8
  br label %"sec$MODmath5"
  br label %endif_5

"sec$MODmath5":                                   ; preds = %endif_5, %if_5
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"cotan$MODmath"(double %angle) #0 {
"cotan$MODmath":
  %t = alloca double, align 8
  %ret = alloca double, align 8
  %"cotan$MODmath1" = alloca i8, align 1
  %angle_local = alloca double, align 8
  store double %angle, ptr %angle_local, align 8
  %angle2 = load double, ptr %angle_local, align 8
  %"tan$MODmath_ret" = call double @"tan$MODmath"(double %angle2)
  store double %"tan$MODmath_ret", ptr %t, align 8
  %t3 = load double, ptr %t, align 8
  %ueq = fcmp ueq double %t3, 0.000000e+00
  %cmp = zext i1 %ueq to i32
  %if_cond = icmp ne i32 %cmp, 0
  br i1 %if_cond, label %if_6, label %else_6

endif_6:                                          ; preds = %else_6, %if_6
  %t4 = load double, ptr %t, align 8
  %fdiv = fdiv double 1.000000e+00, %t4
  store double %fdiv, ptr %ret, align 8
  br label %"cotan$MODmath5"

else_6:                                           ; preds = %"cotan$MODmath"
  br label %endif_6

if_6:                                             ; preds = %"cotan$MODmath"
  call void (ptr, ...) @"perror$MODstd"(ptr @.str.4)
  store double 0.000000e+00, ptr %ret, align 8
  br label %"cotan$MODmath5"
  br label %endif_6

"cotan$MODmath5":                                 ; preds = %endif_6, %if_6
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"deg2rad$MODmath"(double %deg) #0 {
"deg2rad$MODmath":
  %ret = alloca double, align 8
  %"deg2rad$MODmath1" = alloca i8, align 1
  %deg_local = alloca double, align 8
  store double %deg, ptr %deg_local, align 8
  %deg2 = load double, ptr %deg_local, align 8
  %fmul = fmul double %deg2, 0x400921FB00000000
  %fdiv = fdiv double %fmul, 1.800000e+02
  store double %fdiv, ptr %ret, align 8
  br label %"deg2rad$MODmath3"

"deg2rad$MODmath3":                               ; preds = %"deg2rad$MODmath"
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"rad2deg$MODmath"(double %rad) #0 {
"rad2deg$MODmath":
  %ret = alloca double, align 8
  %"rad2deg$MODmath1" = alloca i8, align 1
  %rad_local = alloca double, align 8
  store double %rad, ptr %rad_local, align 8
  %rad2 = load double, ptr %rad_local, align 8
  %fmul = fmul double 1.800000e+02, %rad2
  %fdiv = fdiv double %fmul, 0x400921FB00000000
  store double %fdiv, ptr %ret, align 8
  br label %"rad2deg$MODmath3"

"rad2deg$MODmath3":                               ; preds = %"rad2deg$MODmath"
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

define double @"ec_cuad$MODmath"(double %a, double %b, double %c, i1 %return_first) #0 {
"ec_cuad$MODmath":
  %x2 = alloca double, align 8
  %x1 = alloca double, align 8
  %ret = alloca double, align 8
  %"ec_cuad$MODmath1" = alloca i8, align 1
  %a_local = alloca double, align 8
  store double %a, ptr %a_local, align 8
  %b_local = alloca double, align 8
  store double %b, ptr %b_local, align 8
  %c_local = alloca double, align 8
  store double %c, ptr %c_local, align 8
  %return_first_local = alloca i1, align 1
  store i1 %return_first, ptr %return_first_local, align 1
  %b2 = load double, ptr %b_local, align 8
  %fneg = fsub double 0.000000e+00, %b2
  %b3 = load double, ptr %b_local, align 8
  %"pow$MODmath_ret" = call double @"pow$MODmath"(double %b3, i32 2)
  %a4 = load double, ptr %a_local, align 8
  %fmul = fmul double 4.000000e+00, %a4
  %c5 = load double, ptr %c_local, align 8
  %fmul6 = fmul double %fmul, %c5
  %fsub = fsub double %"pow$MODmath_ret", %fmul6
  %"sqrt$MODmath_ret" = call double @"sqrt$MODmath"(double %fsub)
  %faddtmp = fadd double %fneg, %"sqrt$MODmath_ret"
  %a7 = load double, ptr %a_local, align 8
  %fmul8 = fmul double 2.000000e+00, %a7
  %fdiv = fdiv double %faddtmp, %fmul8
  store double %fdiv, ptr %x1, align 8
  %b9 = load double, ptr %b_local, align 8
  %fneg10 = fsub double 0.000000e+00, %b9
  %b11 = load double, ptr %b_local, align 8
  %"pow$MODmath_ret12" = call double @"pow$MODmath"(double %b11, i32 2)
  %a13 = load double, ptr %a_local, align 8
  %fmul14 = fmul double 4.000000e+00, %a13
  %c15 = load double, ptr %c_local, align 8
  %fmul16 = fmul double %fmul14, %c15
  %fsub17 = fsub double %"pow$MODmath_ret12", %fmul16
  %"sqrt$MODmath_ret18" = call double @"sqrt$MODmath"(double %fsub17)
  %fsub19 = fsub double %fneg10, %"sqrt$MODmath_ret18"
  %a20 = load double, ptr %a_local, align 8
  %fmul21 = fmul double 2.000000e+00, %a20
  %fdiv22 = fdiv double %fsub19, %fmul21
  store double %fdiv22, ptr %x2, align 8
  %return_first23 = load i1, ptr %return_first_local, align 1
  %if_cond = icmp ne i1 %return_first23, false
  br i1 %if_cond, label %if_7, label %else_7

endif_7:                                          ; preds = %else_7, %if_7
  %x225 = load double, ptr %x2, align 8
  store double %x225, ptr %ret, align 8
  br label %"ec_cuad$MODmath26"

else_7:                                           ; preds = %"ec_cuad$MODmath"
  br label %endif_7

if_7:                                             ; preds = %"ec_cuad$MODmath"
  %x124 = load double, ptr %x1, align 8
  store double %x124, ptr %ret, align 8
  br label %"ec_cuad$MODmath26"
  br label %endif_7

"ec_cuad$MODmath26":                              ; preds = %endif_7, %if_7
  %ret_load = load double, ptr %ret, align 8
  ret double %ret_load
}

declare i32 @"db_to_int$MODmath"(double) #0

define %Color256 @"to_256$MODcolor"(ptr byval(%Color) align 8 %c) #0 {
"to_256$MODcolor":
  %ret = alloca %Color256, align 8
  %"to_256$MODcolor1" = alloca i8, align 1
  %field_ptr = getelementptr inbounds nuw %Color, ptr %c, i32 0, i32 0
  %load_prop = load double, ptr %field_ptr, align 8
  %fmul = fmul double %load_prop, 2.550000e+02
  %"db_to_int$MODmath_ret" = call i32 @"db_to_int$MODmath"(double %fmul)
  %0 = insertvalue %Color256 undef, i32 %"db_to_int$MODmath_ret", 0
  %field_ptr2 = getelementptr inbounds nuw %Color, ptr %c, i32 0, i32 1
  %load_prop3 = load double, ptr %field_ptr2, align 8
  %fmul4 = fmul double %load_prop3, 2.550000e+02
  %"db_to_int$MODmath_ret5" = call i32 @"db_to_int$MODmath"(double %fmul4)
  %1 = insertvalue %Color256 %0, i32 %"db_to_int$MODmath_ret5", 1
  %field_ptr6 = getelementptr inbounds nuw %Color, ptr %c, i32 0, i32 2
  %load_prop7 = load double, ptr %field_ptr6, align 8
  %fmul8 = fmul double %load_prop7, 2.550000e+02
  %"db_to_int$MODmath_ret9" = call i32 @"db_to_int$MODmath"(double %fmul8)
  %2 = insertvalue %Color256 %1, i32 %"db_to_int$MODmath_ret9", 2
  %field_ptr10 = getelementptr inbounds nuw %Color, ptr %c, i32 0, i32 3
  %load_prop11 = load double, ptr %field_ptr10, align 8
  %fmul12 = fmul double %load_prop11, 2.550000e+02
  %"db_to_int$MODmath_ret13" = call i32 @"db_to_int$MODmath"(double %fmul12)
  %3 = insertvalue %Color256 %2, i32 %"db_to_int$MODmath_ret13", 3
  store %Color256 %3, ptr %ret, align 4
  br label %"to_256$MODcolor14"

"to_256$MODcolor14":                              ; preds = %"to_256$MODcolor"
  %ret_load = load %Color256, ptr %ret, align 4
  ret %Color256 %ret_load
}

define void @"to_unit$MODcolor"(ptr sret(%Color) align 8 %__yshidden_ret__, %Color256 %c) #0 {
"to_unit$MODcolor":
  %ret = alloca %Color, align 8
  %"to_unit$MODcolor1" = alloca i8, align 1
  %c_local = alloca %Color256, align 8
  store %Color256 %c, ptr %c_local, align 4
  %field_ptr = getelementptr inbounds nuw %Color256, ptr %c_local, i32 0, i32 0
  %load_prop = load i32, ptr %field_ptr, align 4
  %f_lhs = sitofp i32 %load_prop to double
  %fdiv = fdiv double %f_lhs, 2.550000e+02
  %0 = insertvalue %Color undef, double %fdiv, 0
  %field_ptr2 = getelementptr inbounds nuw %Color256, ptr %c_local, i32 0, i32 1
  %load_prop3 = load i32, ptr %field_ptr2, align 4
  %f_lhs4 = sitofp i32 %load_prop3 to double
  %fdiv5 = fdiv double %f_lhs4, 2.550000e+02
  %1 = insertvalue %Color %0, double %fdiv5, 1
  %field_ptr6 = getelementptr inbounds nuw %Color256, ptr %c_local, i32 0, i32 2
  %load_prop7 = load i32, ptr %field_ptr6, align 4
  %f_lhs8 = sitofp i32 %load_prop7 to double
  %fdiv9 = fdiv double %f_lhs8, 2.550000e+02
  %2 = insertvalue %Color %1, double %fdiv9, 2
  %field_ptr10 = getelementptr inbounds nuw %Color256, ptr %c_local, i32 0, i32 3
  %load_prop11 = load i32, ptr %field_ptr10, align 4
  %f_lhs12 = sitofp i32 %load_prop11 to double
  %fdiv13 = fdiv double %f_lhs12, 2.550000e+02
  %3 = insertvalue %Color %2, double %fdiv13, 3
  store %Color %3, ptr %ret, align 8
  br label %"to_unit$MODcolor14"

"to_unit$MODcolor14":                             ; preds = %"to_unit$MODcolor"
  %ret_indirect_load = load %Color, ptr %ret, align 8
  store %Color %ret_indirect_load, ptr %__yshidden_ret__, align 8
  ret void
}

attributes #0 = { "stackrealign" }
