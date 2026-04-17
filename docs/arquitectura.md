# Arquitectura
El sentido de las flechas indican la dependecia de los modulos. Para poder iniciar una instancia de IO el Kernel Scheduler debe estar encendido 
``` mermaid
graph TD
    CPU["CPU*"] --> SCHEDULER["KERNEL SCHEDULER"]
    CPU --> STICK["MEMORY STICK*"]
    CPU --> K_MEM["KERNEL MEMORY"]
    IO["IO*"] --> SCHEDULER
    STICK --> K_MEM
    SWAP["SWAP"] --> K_MEM
    SCHEDULER --> K_MEM
```