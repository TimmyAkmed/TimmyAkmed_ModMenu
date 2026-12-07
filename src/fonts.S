    .section .rdata,"dr"
    .balign 16
    .globl font_inter_regular, font_inter_regular_end
font_inter_regular: .incbin "third_party/fonts/sub-Regular.ttf"
font_inter_regular_end:
    .balign 16
    .globl font_inter_medium, font_inter_medium_end
font_inter_medium: .incbin "third_party/fonts/sub-Medium.ttf"
font_inter_medium_end:
    .balign 16
    .globl font_inter_semibold, font_inter_semibold_end
font_inter_semibold: .incbin "third_party/fonts/sub-SemiBold.ttf"
font_inter_semibold_end:
    .balign 16
    .globl font_inter_bold, font_inter_bold_end
font_inter_bold: .incbin "third_party/fonts/sub-Bold.ttf"
font_inter_bold_end:
