--TEST--
Backed properties with a single hook can have asymmetric visibility
--FILE--
<?php

class Example
{
    public private(set) int $get = 1 { get => $this->get; }
    public private(set) int $set = 2 { set => $value; }

    public function update(): void {
        $this->get = 3;
        $this->set = 4;
    }
}

$example = new Example();
$example->update();
var_dump($example->get, $example->set);

?>
--EXPECT--
int(3)
int(4)
