<?php
declare(strict_types=1);

function id(int $x): int {
    return $x;
}

function run() {
    $a = ["1", "2"];
    var_dump(array_map('id', $a));
}

run();
