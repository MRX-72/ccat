// Go sample
package main

import (
    "fmt"
    "strings"
)

type Point struct {
    X, Y float64
}

func (p Point) Norm() float64 {
    return p.X*p.X + p.Y*p.Y
}

func main() {
    raw := `hello
world`
    parts := strings.Split(raw, "\n")
    nums := []int{1, 2, 3}
    fmt.Printf("%s %d %v\n", parts[0], len(nums), true)
}
