CC = gcc
CFLAGS = -Wall -Wextra

STEPS = step1 step2 step3 step4 step5 step6 step7
FINAL = step8_final_code

all: $(STEPS) simulator assembler

# Pour chaque étape (stepN.c)
$(STEPS): %: %.c
	$(CC) $(CFLAGS) -o $@ $<

# version finale : plusieurs fichiers
simulator: $(FINAL)/simulator.c $(FINAL)/m2m.c $(FINAL)/m2m.h
	$(CC) $(CFLAGS) -o simulator $(FINAL)/simulator.c $(FINAL)/m2m.c

assembler: $(FINAL)/assembler.c $(FINAL)/m2m.c $(FINAL)/m2m.h
	$(CC) $(CFLAGS) -o assembler $(FINAL)/assembler.c $(FINAL)/m2m.c

clean:
	rm -f $(STEPS) simulator assembler

.PHONY: all clean
