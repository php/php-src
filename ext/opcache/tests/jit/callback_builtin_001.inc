<?php
function inc($x) {
    return $x + 1;
}

function run() {
    $packed = [1, 2, 3];
    var_dump(array_map('inc', $packed));
    var_dump(array_map(fn($x) => $x + 1, $packed));

    $holes = [1, 2, 3];
    unset($holes[1]);
    var_dump(array_map(fn($x) => $x + 1, $holes));

    $hash = ["a" => 1, "b" => 2];
    var_dump(array_map(fn($x) => $x + 1, $hash));

    var_dump(array_map(fn($x) => $x + 1, []));
    var_dump(array_filter([]));

    $vals = [1, 0, 2, 0, 3];
    var_dump(array_filter($vals, fn($x) => $x > 0));

    $named = ["b" => 2, "a" => 1];
    usort($named, fn($x, $y) => $x <=> $y);
    var_dump($named);

    $stable = ["x", "y", "z"];
    usort($stable, fn($a, $b) => 0);
    var_dump($stable);

    var_dump(array_map(fn($x, $y) => $x + $y, [1, 2], [10, 20]));
    var_dump(array_filter(["a", "b"], fn($v, $k) => $k == 1, ARRAY_FILTER_USE_BOTH));

    $src = [1, 2, 3];
    try {
        array_map(function ($x) {
            if ($x == 2) {
                throw new Exception("boom");
            }
            return $x;
        }, $src);
        echo "no\n";
    } catch (Exception $e) {
        echo $e->getMessage(), "\n";
    }
    var_dump($src);
}

for ($i = 0; $i < 3; $i++) {
    run();
}

$b = [3, 1, 2];
usort($b, fn($x, $y) => $x > $y);
var_dump($b);
$b = [3, 1, 2];
usort($b, fn($x, $y) => $x > $y);
var_dump($b);
