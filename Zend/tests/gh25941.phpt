--TEST--
GH-25941: Pin closure in zend_call_function() before deprecation check
--FILE--
<?php
echo "--- autoload unregister ---\n";
$x = str_repeat('A', 64);
$fn = #[Deprecated] function (string $class) use ($x) {
    echo "autoload:$class:" . strlen($x) . "\n";
};
unset($x);
spl_autoload_register($fn);
set_error_handler(function () use (&$fn) {
    spl_autoload_unregister($fn);
    $fn = null;
    return true;
});
class_exists('GH25941_NonExistent_1');
restore_error_handler();

echo "--- autoload unregister with exception ---\n";
$y = str_repeat('B', 64);
$fn2 = #[Deprecated] function (string $class) use ($y) {
    echo "unreachable\n";
};
unset($y);
spl_autoload_register($fn2);
set_error_handler(function () use (&$fn2) {
    spl_autoload_unregister($fn2);
    $fn2 = null;
    throw new RuntimeException('abort');
});
try {
    class_exists('GH25941_NonExistent_2');
} catch (RuntimeException $e) {
    echo "caught:" . $e->getMessage() . "\n";
}
restore_error_handler();
echo "done\n";
?>
--EXPECT--
--- autoload unregister ---
autoload:GH25941_NonExistent_1:64
--- autoload unregister with exception ---
caught:abort
done
