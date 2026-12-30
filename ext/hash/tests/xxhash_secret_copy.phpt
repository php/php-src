--TEST--
Hash: xxh3/xxh128 secret contexts remain valid after hash_copy() of a freed original
--EXTENSIONS--
hash
--FILE--
<?php

/* A copied xxh3/xxh128 context must not retain a pointer into the
 * original context. For the secret variants, extSecret points into the
 * original's secret buffer; if the original is freed first, updating or
 * finalizing the copy must not read freed memory. The churn below makes
 * a use-after-free likely to change the result. */

function churn(): void {
    $junk = [];
    for ($i = 0; $i < 2000; $i++) {
        $junk[] = str_repeat(chr(65 + ($i % 26)), 512);
    }
}

$secret = str_repeat("s", 200);
$data = str_repeat("The quick brown fox jumps over the lazy dog. ", 50);

foreach (["xxh3", "xxh128"] as $algo) {
    foreach (["secret" => ["secret" => $secret], "seed" => ["seed" => 42], "default" => []] as $variant => $options) {
        $expected = hash($algo, $data, false, $options);

        $ctx = hash_init($algo, 0, "", $options);
        hash_update($ctx, substr($data, 0, 1000));
        $copy = hash_copy($ctx);
        unset($ctx);
        churn();
        hash_update($copy, substr($data, 1000));
        $actual = hash_final($copy);

        echo $algo, " ", $variant, ": ", $actual === $expected ? "OK" : "MISMATCH $actual !== $expected", "\n";
    }
}

/* Cloning a HashContext goes through the same copy path. */
$ctx = hash_init("xxh128", 0, "", ["secret" => $secret]);
hash_update($ctx, substr($data, 0, 1000));
$clone = clone $ctx;
unset($ctx);
churn();
hash_update($clone, substr($data, 1000));
echo "xxh128 clone: ", hash_final($clone) === hash("xxh128", $data, false, ["secret" => $secret]) ? "OK" : "MISMATCH", "\n";

?>
--EXPECT--
xxh3 secret: OK
xxh3 seed: OK
xxh3 default: OK
xxh128 secret: OK
xxh128 seed: OK
xxh128 default: OK
xxh128 clone: OK
