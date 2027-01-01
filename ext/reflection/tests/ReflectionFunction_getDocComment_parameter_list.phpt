--TEST--
Doc comments in a parameter list do not leak into subsequent declarations
--INI--
opcache.save_comments=1
--FILE--
<?php
interface Search {
    /** Search */
    public function search(int $limit, /** Limit */): array;
    public function clear(): void;
}

var_dump((new ReflectionMethod(Search::class, 'search'))->getDocComment());
var_dump((new ReflectionMethod(Search::class, 'clear'))->getDocComment());

function makeClosure(/** Empty */) {
    return fn() => 42;
}

var_dump((new ReflectionFunction(makeClosure()))->getDocComment());

class User {
    public string $name {
        set(string $value, /** Name */) => trim($value);
        get => $this->name;
    }
}

$property = new ReflectionProperty(User::class, 'name');
var_dump($property->getHook(PropertyHookType::Get)->getDocComment());
?>
--EXPECT--
string(13) "/** Search */"
bool(false)
bool(false)
bool(false)
