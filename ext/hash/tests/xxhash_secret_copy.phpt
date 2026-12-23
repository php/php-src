--TEST--
hash_copy()/clone of xxh3/xxh128 with a secret must not depend on the original context
--EXTENSIONS--
hash
--FILE--
<?php

$data = str_repeat('x', 5400);

foreach (['xxh3', 'xxh128'] as $algo) {
    foreach (['hash_copy', 'clone'] as $mode) {
        $ctx = hash_init($algo, options: ['secret' => str_repeat('A', 256)]);
        hash_update($ctx, substr($data, 0, 1000));
        $copy = $mode === 'hash_copy' ? hash_copy($ctx) : clone $ctx;
        hash_final($ctx);
        unset($ctx);
        $spray = [];
        for ($i = 0; $i < 200; $i++) {
            $spray[] = hash_init($algo, options: ['secret' => str_repeat('B', 256)]);
        }
        hash_update($copy, substr($data, 1000));
        var_dump(hash_final($copy) === hash($algo, $data, options: ['secret' => str_repeat('A', 256)]));
        unset($copy, $spray);
    }

    /* Seed control: a seeded context has no secret pointer to rebase. */
    $ctx = hash_init($algo, options: ['seed' => 42]);
    hash_update($ctx, substr($data, 0, 1000));
    $copy = hash_copy($ctx);
    hash_final($ctx);
    unset($ctx);
    $spray = [];
    for ($i = 0; $i < 200; $i++) {
        $spray[] = hash_init($algo, options: ['secret' => str_repeat('B', 256)]);
    }
    hash_update($copy, substr($data, 1000));
    var_dump(hash_final($copy) === hash($algo, $data, options: ['seed' => 42]));
    unset($copy, $spray);

    /* Default control: extSecret points at the static XXH3_kSecret and
     * must not be rebased onto the copy's secret buffer. */
    $ctx = hash_init($algo);
    hash_update($ctx, substr($data, 0, 1000));
    $copy = hash_copy($ctx);
    hash_final($ctx);
    unset($ctx);
    hash_update($copy, substr($data, 1000));
    var_dump(hash_final($copy) === hash($algo, $data));
    unset($copy);
}
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
