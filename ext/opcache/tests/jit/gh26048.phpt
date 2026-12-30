--TEST--
GH-26048 (zend_jit_trace() segfault on a hooked property passed to a run-time resolved call)
--CREDITS--
LordSalmon
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit_buffer_size=64M
opcache.jit=tracing
opcache.jit_hot_loop=64
opcache.jit_hot_func=127
opcache.jit_hot_return=8
opcache.jit_hot_side_exit=8
--FILE--
<?php

class Model {
    public $hooked {
        get => 5;
    }
}

class Manager {
    function check($value) {
        return $value !== null;
    }
}

function run($manager, $model) {
    $count = 0;
    for ($i = 0; $i < 500; $i++) {
        if ($manager->check($model->hooked)) {
            $count++;
        }
    }
    return $count;
}

var_dump(run(new Manager(), new Model()));

?>
--EXPECT--
int(500)
