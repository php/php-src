--TEST--
array_flatten() frees the partial result after a stack limit Error in the second pass
--SKIPIF--
<?php
if (ini_get('zend.max_allowed_stack_size') === false) {
    die('skip No stack limit support');
}
if (getenv('SKIP_ASAN')) {
    die('skip ASAN needs different stack limit setting due to more stack space usage');
}
?>
--INI--
zend.max_allowed_stack_size=256K
--FILE--
<?php
/* The frames of the second pass can be larger than the frames of the first
 * pass (for example in a debug build). Then, for some nesting levels, the
 * first pass is successful and the second pass throws the stack limit Error.
 * At that time the result holds a part of the values. This test tries many
 * nesting levels, so that each build gets to its own limits. */
$object = new stdClass();
$array = [];
$results = 0;
$errors = 0;
for ($levels = 1; $levels <= 12000; $levels++) {
    $array = ['before' . $levels, $object, $array, [$levels], 'after'];
    if ($levels % 40 !== 0) {
        continue;
    }
    try {
        $result = array_flatten($array);
        if (count($result) !== 4 * $levels) {
            echo "Wrong count for $levels levels\n";
        }
        $results++;
    } catch (Throwable $e) {
        if (!$e instanceof Error || !str_starts_with($e->getMessage(), 'Maximum call stack size')) {
            echo $e::class, ': ', $e->getMessage(), "\n";
        }
        $errors++;
        /* A small depth stays below the stack limit. This call also shows
         * that the failed call removed all recursion flags. */
        if (count(array_flatten($array, 2)) !== 13) {
            echo "Wrong count after the Error for $levels levels\n";
        }
    }
    unset($result, $e);
}
var_dump($results > 0, $errors > 0);

/* The failed calls must not keep a reference to the object. */
$weak = WeakReference::create($object);
unset($array, $object);
var_dump($weak->get());
?>
--EXPECT--
bool(true)
bool(true)
NULL
