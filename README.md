🚀 Nvidia UUID Manager (Kernel-Mode)

Una utilidad avanzada de gestión de identidad de hardware a nivel de kernel para GPUs NVIDIA. Este proyecto permite la modificación dinámica y sutil del UUID (Identificador Único Universal) de la tarjeta gráfica en la memoria del sistema, diseñado para gestión de privacidad.

📖 Descripción General
Este proyecto interactúa directamente con la memoria del driver nvlddmkm.sys de NVIDIA. Utiliza técnicas de Pattern Scanning (Escaneo de Patrones) para localizar dinámicamente las estructuras internas de la GPU, lo que lo hace altamente resistente a las actualizaciones de los controladores de NVIDIA.

El modificador aplica una mutación sutil (cambiando ligeramente los valores hexadecimales cercanos) en lugar de generar un UUID completamente aleatorio. Esto garantiza que la estructura del identificador siga siendo válida para el sistema operativo, evitando bloqueos inesperados en el hardware.

✨ Características Principales
Búsqueda Dinámica de Offsets: No depende de direcciones de memoria estáticas (Hardcoded). Escanea el driver de NVIDIA en busca del patrón de inicialización de la GPU.

Mutación Sutil de UUID: Modifica los bytes del UUID sumando o restando valores mínimos (ej. C0 a C1), manteniendo la integridad estructural.

Hilo Seguro de Espera (KEVENT): Implementa un hilo secundario que espera a que Windows y el driver de NVIDIA terminen de cargarse antes de intentar la modificación, evitando colisiones y pantallazos azules (BSOD).

Descarga Segura (Safe Unload): Utiliza eventos del kernel (KeSetEvent) para garantizar que el hilo de trabajo termine limpiamente antes de que el driver sea descargado, evitando el error DRIVER_UNLOADED_WITHOUT_CANCELLING_PENDING_OPERATIONS.

Ejecución Temprana: Diseñado para ser utilizado con herramientas de arranque (como BootBypass de wesmar) para ejecutarse antes de que los sistemas de telemetría o seguridad estándar se inicien.

🛠️ Arquitectura del Proyecto
Source.cpp: Contiene el punto de entrada del driver (DriverEntry), la gestión del hilo (WorkerThread) y la lógica para evitar pantallazos azules durante la descarga.

NvHelper.h: Contiene la lógica de escaneo de memoria (Pattern Scanning) y la rutina de modificación sutil del UUID.

⚙️ Requisitos y Compilación
Requisitos previos
Visual Studio 2019 / 2022 con la carga de trabajo "Desarrollo para el escritorio con C++".

Windows Driver Kit (WDK) instalado (compatible con tu versión de Visual Studio).

Una GPU NVIDIA (Probado exhaustivamente en la arquitectura Blackwell con los drivers v621.40, pero el escaneo dinámico debería funcionar en arquitecturas Ada y Ampere).

Compilación:

Configura el proyecto en modo Release y plataforma x64.

En las propiedades del proyecto, ve a Vinculador -> Entrada -> Dependencias adicionales y asegúrate de que aux_klib.lib; esté presente.

Compila el proyecto. Se generará el archivo .sys


## ⚙️ Configuración para tu GPU (IMPORTANTE)

Este driver está diseñado para buscar y modificar el UUID en la estructura de memoria de la GPU. Dado que cada tarjeta gráfica tiene un UUID único de fábrica, **debes configurar el código con tu propio UUID antes de compilar**.

Sigue estos pasos:

### 1. Obtén tu UUID original
Abre el Símbolo del Sistema (CMD) y ejecuta:
```cmd
nvidia-smi -q | findstr "UUID"

Verás algo como esto:
GPU UUID : GPU-8a3f21bc-9d4e-4f6a-b7c2-1e5d8f9a0b3c

2. Extrae los primeros 4 bytes
Toma los primeros 4 pares de caracteres hexadecimales después del guion GPU-.
En el ejemplo anterior: GPU-8a3f21bc.

3. Modifica el código fuente
Abre el archivo NvHelper.h y busca la siguiente línea:

uint8_t target_uuid[] = { 0x8A, 0x3F, 0x21, 0xBC };

Reemplaza los valores con los de tu UUID, separando cada par por una coma y añadiendo el prefijo 0x.

Para el ejemplo a3f21bc, la línea quedaría así:

uint8_t target_uuid[] = { 0x8A, 0x3F, 0x21, 0xBC };

(Si tu UUID empieza por e123, la línea sería { 0xE1, 0x23, ... }).


🚀 Despliegue y Uso
Debido a que Windows bloquea la carga de drivers sin firma de forma predeterminada, este proyecto está diseñado para usarse junto con herramientas de bypass de firmas (DSE Bypass) para entornos de prueba, por ejemplo (https://github.com/wesmar/BootBypass)

Copia el archivo generado "driver.sys" a la carpeta del sistema:
C:\Windows\System32\drivers\

Configura tu herramienta de arranque preferida (por ejemplo, BootBypass o un entorno de pruebas con testsigning).

El driver se cargará al inicio, esperará a que nvlddmkm.sys esté en memoria, encontrará el UUID, lo modificará y cerrará el hilo de forma segura.

Puedes verificar el cambio ejecutando en CMD:
nvidia-smi -q | findstr "UUID"

]⚠️ Descargo de Responsabilidad (Disclaimer)
Este software se proporciona únicamente con fines educativos, de investigación de seguridad y pruebas de privacidad. La modificación de identificadores de hardware en el kernel de Windows puede conllevar riesgos de inestabilidad del sistema, conflictos con software de terceros y violaciones de los Términos de Servicio de algunos proveedores. El autor no se hace responsable del mal uso de esta herramienta, de daños a los equipos o de bloqueos de cuentas en plataformas de terceros.

Desarrollado como un desafío técnico para aprendizaje de ingeniería inversa.
