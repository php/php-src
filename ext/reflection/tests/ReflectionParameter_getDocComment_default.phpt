--TEST--
Parameter doc comments are independent of doc comments inside default values
--INI--
opcache.save_comments=1
--FILE--
<?php
class Config {
    public function __construct(
        /** Options */ public array $options = [/** Timeout */ 'timeout' => 30],
        /** Handler */ public Closure $handler = static function () {},
    ) {}
}

$config = new Config();
foreach ((new ReflectionMethod(Config::class, '__construct'))->getParameters() as $param) {
    var_dump($param->getDocComment());
    var_dump((new ReflectionProperty(Config::class, $param->getName()))->getDocComment());
}
var_dump((new ReflectionFunction($config->handler))->getDocComment());

function test(
    array $items = [/** Item */ 1],
    /** Before */ array $values = [/** Item */ 1] /** After */,
    /** Callback */ Closure $callback = /** Default */ static function () {},
) {}

[$items, $values, $callback] = (new ReflectionFunction('test'))->getParameters();
var_dump($items->getDocComment());
var_dump($values->getDocComment());
var_dump($callback->getDocComment());
var_dump((new ReflectionFunction($callback->getDefaultValue()))->getDocComment());
?>
--EXPECT--
string(14) "/** Options */"
string(14) "/** Options */"
string(14) "/** Handler */"
string(14) "/** Handler */"
bool(false)
bool(false)
string(12) "/** After */"
string(15) "/** Callback */"
string(14) "/** Default */"
