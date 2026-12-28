# A comment
require 'json'

module Sample
  class Point
    attr_reader :x

    def initialize(x = 0)
      @x = x
    end

    def text
      "x is #{@x}" + 'plain' if @x =~ /\d+/
    end
  end
end

=begin
A long comment
=end
puts [1, 2].map { |n| n * 1.5 }
