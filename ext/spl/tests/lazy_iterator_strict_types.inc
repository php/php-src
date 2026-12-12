<?php
/* No strict_types: helpers for lazy_iterator_strict_types.phpt. */

function weak_make_map(callable $f) {
    return iterator_map(['1'], $f);
}

function weak_consume($it) {
    try {
        foreach ($it as $v) {
            var_dump($v);
        }
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}

function weak_to_array($it) {
    try {
        var_dump(iterator_to_array($it));
    } catch (TypeError $e) {
        echo $e->getMessage(), "\n";
    }
}
