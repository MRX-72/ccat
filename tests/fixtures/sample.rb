# Ruby sample
require "json"

class Greeter
  attr_reader :name

  def initialize(name)
    @name = name
  end

  def greet
    puts "Hello, #{@name}!"
  end
end

data = { "count" => 3, "ok" => true }
Greeter.new("world").greet
puts JSON.generate(data, nil)
