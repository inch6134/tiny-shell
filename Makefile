CXX = g++
CXXFLAGS = -Wall -g

# Source files
SRCS = tsh.cc jobs.cc helper-routines.cc
OBJS = $(SRCS:.cc=.o)

# Target executable
TARGET = tsh

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^

%.o: %.cc
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
