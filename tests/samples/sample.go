package main

import "fmt"

type Point struct {
	X, Y int
}

/* Prints a point. */
func (p *Point) Print() error {
	raw := `a
raw string`
	for i := range 3 {
		fmt.Println(raw, p.X, i, 'x', "text") // print
	}
	return nil
}
