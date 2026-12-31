<?php
try {
    opcache_compile_file(__DIR__ . '/preload_overwritten_prop_init.inc', false);
} catch (ValueError $e) {
    echo $e->getMessage(), "\n";
}
