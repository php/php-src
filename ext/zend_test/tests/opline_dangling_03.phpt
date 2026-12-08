--TEST--
UAF on EG(current_execute_data) during destroy_op_array() in zend_leave_helper
--EXTENSIONS--
zend_test
--ENV--
USE_ZEND_ALLOC=0
--SKIPIF--
<?php
if (getenv("ZEND_MM_DEBUG")) {
    die("skip zend_test.observe_opline_in_zendmm not compatible with ZEND_MM_DEBUG");
}
?>
--FILE--
<?php
ini_set('zend_test.observe_opline_in_zendmm', '1');

eval('try { $a = 1; } catch (Throwable $e) {}');

function run_eval(): int {
    $local = 40;
    return eval('
        try {
            $inner = $local + 2;
            $fn = static fn(int $v): int => $v;
            return $fn($inner);
        } catch (Throwable $e) {
            return 0;
        }
    ');
}

var_dump(run_eval());
ini_set('zend_test.observe_opline_in_zendmm', '0');
echo "Done.\n";
?>
--EXPECT--
int(42)
Done.
