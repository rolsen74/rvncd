VERSION = 1
REVISION = 47

.macro DATE
.ascii "20.12.2026"
.endm

.macro VERS
.ascii "rVNCd 1.47"
.endm

.macro VSTRING
.ascii "rVNCd 1.47 (20.12.2026)"
.byte 13,10,0
.endm

.macro VERSTAG
.byte 0
.ascii "$VER: rVNCd 1.47 (20.12.2026)"
.byte 0
.endm
