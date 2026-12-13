--TEST--
iterator_find(), iterator_find_key(), iterator_any(), iterator_all(): a callback that can read the key always gets it
--INI--
zend.exception_ignore_args=0
--FILE--
<?php
namespace Test;

function show(string $what, array $args): bool {
    echo '  ', str_pad($what, 26), json_encode($args), "\n";
    return false;
}

function declared($value, $key = 'default') { return show(__FUNCTION__, [$value, $key]); }
function variadic(...$args) { return show(__FUNCTION__, $args); }
function get_args($value) { return show(__FUNCTION__, func_get_args()); }
function get_args_qualified($value) { return show(__FUNCTION__, \func_get_args()); }
function get_args_case($value) { return show(__FUNCTION__, FUNC_GET_ARGS()); }
function get_arg($value) { return show(__FUNCTION__, [$value, func_get_arg(1)]); }
function num_args($value) { return show(__FUNCTION__, [$value, func_num_args()]); }
function num_args_qualified($value) { return show(__FUNCTION__, [$value, \func_num_args()]); }
function cuf($value) { return show(__FUNCTION__, \call_user_func('func_get_args')); }
function cuf_array($value) { return show(__FUNCTION__, \call_user_func_array('FUNC_GET_ARGS', [])); }
function value_only($value) { return show(__FUNCTION__, [$value, count((new \Exception)->getTrace()[0]['args'])]); }
function no_parameters() { return show(__FUNCTION__, [count((new \Exception)->getTrace()[0]['args'])]); }

class C {
    public function __call($name, $args) { return show('__call', $args); }
    public static function method($value) { return show(__METHOD__, func_get_args()); }
    public function __invoke($value) { return show(__METHOD__, func_get_args()); }
}

$callbacks = [
    declared(...), variadic(...), get_args(...), get_args_qualified(...), get_args_case(...),
    get_arg(...), num_args(...), num_args_qualified(...), cuf(...), cuf_array(...), value_only(...), no_parameters(...),
    'Test\get_args', [new C, 'missing'], [C::class, 'method'], new C,
    fn ($value) => show('arrow function', func_get_args()),
];

function entries() { yield 'k' => 'v'; }

foreach (['iterator_find', 'iterator_find_key', 'iterator_any', 'iterator_all'] as $function) {
    foreach (['array' => ['k' => 'v'], 'generator' => entries()] as $type => $source) {
        echo "$function, $type\n";
        foreach ($callbacks as $callback) {
            $function($type === 'array' ? $source : entries(), $callback);
        }
    }
}

?>
--EXPECT--
iterator_find, array
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_find, generator
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_find_key, array
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_find_key, generator
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_any, array
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_any, generator
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_all, array
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
iterator_all, generator
  Test\declared             ["v","k"]
  Test\variadic             ["v","k"]
  Test\get_args             ["v","k"]
  Test\get_args_qualified   ["v","k"]
  Test\get_args_case        ["v","k"]
  Test\get_arg              ["v","k"]
  Test\num_args             ["v",2]
  Test\num_args_qualified   ["v",2]
  Test\cuf                  ["v","k"]
  Test\cuf_array            ["v","k"]
  Test\value_only           ["v",1]
  Test\no_parameters        [1]
  Test\get_args             ["v","k"]
  __call                    ["v","k"]
  Test\C::method            ["v","k"]
  Test\C::__invoke          ["v","k"]
  arrow function            ["v","k"]
