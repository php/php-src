--TEST--
GH-26520 (Tracing JIT on aarch64: ir_patch() scans jump tables as code and abort()s when linking a side trace)
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=tracing
opcache.jit_buffer_size=128M
opcache.jit_hot_func=1
opcache.jit_hot_loop=1
opcache.jit_hot_return=1
opcache.jit_hot_side_exit=1
--EXTENSIONS--
opcache
--FILE--
<?php
/* The switch below is compiled with a jump table. Linking a side trace
 * for another case must not scan that jump table as code: on aarch64 a
 * slot can look like a TBZ/TBNZ branch to the exit being linked, which
 * either rewrites the slot or abort()s. Whether that happens depends
 * on where the JIT buffer is mapped, so this test may also pass on an
 * unpatched build; it exercises the side trace linking path either
 * way. */
function f(int $x): int {
    switch ($x) {
        case 0: return $x + 0;
        case 1: return $x + 1;
        case 2: return $x + 2;
        case 3: return $x + 3;
        case 4: return $x + 4;
        case 5: return $x + 5;
        case 6: return $x + 6;
        case 7: return $x + 7;
        case 8: return $x + 8;
        case 9: return $x + 9;
        case 10: return $x + 10;
        case 11: return $x + 11;
        case 12: return $x + 12;
        case 13: return $x + 13;
        case 14: return $x + 14;
        case 15: return $x + 15;
        case 16: return $x + 16;
        case 17: return $x + 17;
        case 18: return $x + 18;
        case 19: return $x + 19;
        case 20: return $x + 20;
        case 21: return $x + 21;
        case 22: return $x + 22;
        case 23: return $x + 23;
        case 24: return $x + 24;
        case 25: return $x + 25;
        case 26: return $x + 26;
        case 27: return $x + 27;
        case 28: return $x + 28;
        case 29: return $x + 29;
        case 30: return $x + 30;
        case 31: return $x + 31;
        case 32: return $x + 32;
        case 33: return $x + 33;
        case 34: return $x + 34;
        case 35: return $x + 35;
        case 36: return $x + 36;
        case 37: return $x + 37;
        case 38: return $x + 38;
        case 39: return $x + 39;
        case 40: return $x + 40;
        case 41: return $x + 41;
        case 42: return $x + 42;
        case 43: return $x + 43;
        case 44: return $x + 44;
        case 45: return $x + 45;
        case 46: return $x + 46;
        case 47: return $x + 47;
        case 48: return $x + 48;
        case 49: return $x + 49;
        case 50: return $x + 50;
        case 51: return $x + 51;
        case 52: return $x + 52;
        case 53: return $x + 53;
        case 54: return $x + 54;
        case 55: return $x + 55;
        case 56: return $x + 56;
        case 57: return $x + 57;
        case 58: return $x + 58;
        case 59: return $x + 59;
        case 60: return $x + 60;
        case 61: return $x + 61;
        case 62: return $x + 62;
        case 63: return $x + 63;
        case 64: return $x + 64;
        case 65: return $x + 65;
        case 66: return $x + 66;
        case 67: return $x + 67;
        case 68: return $x + 68;
        case 69: return $x + 69;
        case 70: return $x + 70;
        case 71: return $x + 71;
        case 72: return $x + 72;
        case 73: return $x + 73;
        case 74: return $x + 74;
        case 75: return $x + 75;
        case 76: return $x + 76;
        case 77: return $x + 77;
        case 78: return $x + 78;
        case 79: return $x + 79;
        case 80: return $x + 80;
        case 81: return $x + 81;
        case 82: return $x + 82;
        case 83: return $x + 83;
        case 84: return $x + 84;
        case 85: return $x + 85;
        case 86: return $x + 86;
        case 87: return $x + 87;
        case 88: return $x + 88;
        case 89: return $x + 89;
        case 90: return $x + 90;
        case 91: return $x + 91;
        case 92: return $x + 92;
        case 93: return $x + 93;
        case 94: return $x + 94;
        case 95: return $x + 95;
        case 96: return $x + 96;
        case 97: return $x + 97;
        case 98: return $x + 98;
        case 99: return $x + 99;
    }
    return -1;
}

function run(int $k, int $n): int {
    $s = 0;
    for ($i = 0; $i < $n; $i++) {
        $s += f($k);
    }
    return $s;
}

/* Compile the root trace for case 0 first, then link side traces for
 * the other cases. */
$s = run(0, 300);
for ($k = 1; $k < 100; $k++) {
    $s += run($k, 40);
}
echo $s, "\n";
?>
--EXPECT--
396000
